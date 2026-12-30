// The start: which of its jobs this program was started for.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Runtime.Versioning;
using System.Threading;

// WPF draws each screen at its own scale only for a program that says it knows this framework.
[assembly: TargetFramework(".NETFramework,Version=v4.8", FrameworkDisplayName = ".NET Framework 4.8")]
[assembly: AssemblyTitle("Gran Turismo 5")]

namespace Gt5Launcher
{
    static class Program
    {
        [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr value);
        [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
        static readonly IntPtr EachScreen = new IntPtr(-4);   // sharp on each screen, the window follows from one to the other

        // Nothing of WPF or Windows Forms may be loaded before the scale is settled, so Main itself names none of it.
        [STAThread]
        static int Main(string[] args)
        {
            string job = args.Length > 0 ? args[0] : "";
            if (job == "--wheel-reader") { WheelReader(args); return 0; }
            if (job == "--fix-shortcut") { FixMovedShortcut(); return 0; }
            if (job == "--psp-driver") return PspDriver.Run(args);
            try { if (!SetProcessDpiAwarenessContext(EachScreen)) SetProcessDPIAware(); } catch { try { SetProcessDPIAware(); } catch { } }
            AppDomain.CurrentDomain.UnhandledException += delegate (object s, UnhandledExceptionEventArgs e) { Oops(e.ExceptionObject as Exception, false); };
            // --save-report [folder]: the report of the last run as a ZIP in that folder (else on the desktop), with no window.
            if (job == "--save-report")
            {
                var p = new Paths();
                try { ProblemReport.Save(p, ProblemReport.LastRun(p), args.Length > 1 ? args[1] : null, null); } catch { }
                return 0;
            }
            if (job == "--screenshot") { quiet = true; return Shots1(args); }
            // --update-window <install folder> <launcher> [update.ps1 arguments]: how launchers before this one updated, from a copy of the
            // program that stands in the install (which can be this one already, while theirs still runs).
            if (job == "--update-window" && args.Length >= 3) { UpdateFor(args); return 0; }
            // One launcher per install: a second start brings the open one to the front instead (two would each write settings.bat over the
            // other's changes, and an update can't replace an open one).
            bool first;
            string dir = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\').ToLowerInvariant();
            uint h = 2166136261;   // FNV-1a of the folder: the same name in every run
            foreach (char c in dir) { h ^= c; h *= 16777619; }
            one = new Mutex(true, "Local\\GT5Launcher-" + h.ToString("x8"), out first);
            if (!first) { ShowOther(dir); return 0; }
            // --play: press Play straight away (a "play directly" shortcut).
            // --page <id>, --small: the launcher an update has just replaced was there, or minimised (Again).
            int at = Array.IndexOf(args, "--page");
            // --update [update.ps1 arguments]: update straight away.
            Window1(Array.IndexOf(args, "--play") >= 0, at >= 0 && at + 1 < args.Length ? args[at + 1] : "play", Array.IndexOf(args, "--small") >= 0,
                    job == "--update" ? string.Join(" ", args, 1, args.Length - 1) : null);
            GC.KeepAlive(one);
            return 0;
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        static void WheelReader(string[] args) { WheelReaderHost.Run(args); }
        [MethodImpl(MethodImplOptions.NoInlining)]
        static int Shots1(string[] args) { return Shots.Run(args); }
        [MethodImpl(MethodImplOptions.NoInlining)]
        static void Window1(bool play, string page, bool small, string update)
        {
            var app = new System.Windows.Application { ShutdownMode = System.Windows.ShutdownMode.OnMainWindowClose };
            app.DispatcherUnhandledException += delegate (object s, System.Windows.Threading.DispatcherUnhandledExceptionEventArgs e) { e.Handled = true; Oops(e.Exception, true); };
            var at = new Paths(); if (at.Root != null) OwnFolder.Repair(at.Root);
            var hub = new Hub(at, false);
            var w = new MainWindow(hub, page);
            if (small) w.WindowState = System.Windows.WindowState.Minimized;
            // Behind the first picture: what isn't needed for it.
            w.ContentRendered += delegate
            {
                hub.Later(delegate
                {
                    hub.Begin();
                    if (play) hub.Game.Play();
                    if (update != null) hub.Up.Asked(update);
                    var th = new Thread(delegate () { FixMovedShortcut(); FixInstallersFolder(); OldCopies(); }); th.SetApartmentState(ApartmentState.STA); th.IsBackground = true; th.Start();
                });
            };
            said = delegate (string line) { hub.Say(line); };
            app.Run(w);
        }
        // The copies older launchers updated from (one still running stays).
        static void OldCopies()
        {
            foreach (string d in new[] { Path.GetTempPath(), Path.Combine(AppDomain.CurrentDomain.BaseDirectory, ".gt5", "updater") })
                try { foreach (string f in Directory.GetFiles(d, "GT5Updater*.exe")) { try { File.Delete(f); } catch { } } } catch { }
        }
        // The install's launcher does it, as soon as the one that asked has closed.
        static void UpdateFor(string[] args)
        {
            string root = args[1].TrimEnd('\\'), exe = args[2], rest = "";
            for (int i = 3; i < args.Length; i++) rest += " \"" + args[i].Replace("\"", "") + "\"";
            if (!File.Exists(exe)) exe = Path.Combine(root, "GT5Launcher.exe");
            for (int i = 0; i < 60 && Open(root) != null; i++) Thread.Sleep(500);
            try { Process.Start(new ProcessStartInfo(exe, "--update" + rest) { WorkingDirectory = root, UseShellExecute = false }); } catch { }
        }

        // An error nothing in the launcher caught: launcher.log gets it (a report takes the log along), and the launcher stays open. Each error
        // is told once, in one line.
        public static bool Pictures { get { return quiet; } }
        static bool quiet;
        static Action<string> said;
        static readonly List<string> told = new List<string>();
        static void Oops(Exception e, bool goesOn)
        {
            // Windows resets a graphics card that stopped, and its window manager is gone for a moment: nothing the launcher can't live with.
            var com = e as System.Runtime.InteropServices.COMException;
            bool reset = com != null && com.ErrorCode == unchecked((int)0x80263001) && goesOn;
            string what = e == null ? "unknown error" : e.GetType().Name + ": " + e.Message;
            string all = e == null ? what : e.ToString();
            if (all.Length > 6000) all = all.Substring(0, 6000);
            bool first;
            lock (told) { first = !told.Contains(what) && told.Count < 20; if (first) told.Add(what); }
            if (!first) return;
            try { var p = new Paths(); if (File.Exists(p.PlayBat)) ProblemReport.Log(p, reset ? "the window manager was gone for a moment (Windows reset the graphics card)" : "launcher error" + (goesOn ? "" : " (the launcher closes)") + ": " + all); } catch { }
            if (quiet) { try { Console.Error.WriteLine(all); } catch { } Environment.Exit(3); return; }
            if (goesOn && !reset && said != null) try { said(T.Get("e.oops")); } catch { }
        }

        // The install folder was moved (to an SSD, another drive): the desktop shortcut the installer made still points
        // at the old place. Started from the new place, the launcher points it here, and only when the shortcut's own
        // target is gone or is the folder this install was moved from (Help > Move the install), so another install's
        // shortcut is never taken over. GT5_INSTALL_LNKDIR (as for the installer)
        // names another folder for the shortcut; "--fix-shortcut" does only this and exits (for testing).
        static void FixMovedShortcut()
        {
            try
            {
                string me = Hub.Me;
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
                if (string.IsNullOrEmpty(target)) return;
                if (!string.Equals(Path.GetFileName(target), "GT5Launcher.exe", StringComparison.OrdinalIgnoreCase)) return;
                string dir = Path.GetDirectoryName(me);
                if (File.Exists(target))
                {
                    string old = MovedInstall.Old(dir);
                    if (old == null || !MovedInstall.Same(old, Path.GetDirectoryName(target))) return;
                }
                st.InvokeMember("TargetPath", BindingFlags.SetProperty, null, sc, new object[] { me });
                st.InvokeMember("WorkingDirectory", BindingFlags.SetProperty, null, sc, new object[] { dir });
                string ico = Path.Combine(Path.Combine(dir, "tools"), "gt5.ico");
                if (File.Exists(ico)) st.InvokeMember("IconLocation", BindingFlags.SetProperty, null, sc, new object[] { ico + ",0" });
                st.InvokeMember("Save", BindingFlags.InvokeMethod, null, sc, null);
            }
            catch { }
        }

        // The folder GT5-Installer.bat offers next time (it notes the one it installed to): this one, when that one is gone.
        static void FixInstallersFolder()
        {
            try
            {
                if (!string.IsNullOrEmpty(Environment.GetEnvironmentVariable("GT5_INSTALL_LNKDIR"))) return;   // a test
                using (var k = Microsoft.Win32.Registry.CurrentUser.OpenSubKey(@"Software\GT5-PC-installer", true))
                {
                    string was = k == null ? null : k.GetValue("Dest") as string, here = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\');
                    if (!string.IsNullOrEmpty(was) && !Directory.Exists(was) && Directory.Exists(Path.Combine(here, "GT5"))) k.SetValue("Dest", here);
                }
            }
            catch { }
        }

        static Mutex one;
        // The program that now stands where this one was started from takes over (an update): the name that lets only one run is given up
        // first, or the new one would only bring this one to the front.
        public static void Again(string page, Action<string> failed, Action close, bool small)
        {
            string exe = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "GT5Launcher.exe");
            try
            {
                one.ReleaseMutex(); one.Close();
                Process.Start(new ProcessStartInfo(exe, "--page " + page + (small ? " --small" : "")) { WorkingDirectory = AppDomain.CurrentDomain.BaseDirectory, UseShellExecute = false });
            }
            catch (Exception e) { failed(e.Message); return; }
            close();
        }
        [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
        [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int cmd);
        [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);

        // The launcher already open from this folder (also one an update renamed while it ran): to the front.
        static void ShowOther(string dir)
        {
            try
            {
                var p = Open(dir); if (p == null) return;
                IntPtr w = p.MainWindowHandle;
                if (IsIconic(w)) ShowWindow(w, 9);   // SW_RESTORE
                SetForegroundWindow(w);
            }
            catch { }
        }
        static Process Open(string dir)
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
                        if (p.MainWindowHandle != IntPtr.Zero) return p;
                    }
                    catch { }
                }
            }
            catch { }
            return null;
        }
    }
}
