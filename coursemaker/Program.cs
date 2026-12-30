// GT5 Course Maker: a track editor for the Gran Turismo 5 PC recompilation.
// Built on your PC by coursemaker\build-coursemaker.ps1 with the C# compiler that comes with Windows
// (.NET Framework 4), so nothing prebuilt is downloaded. C# 5 only: that is what that compiler takes.
//
//   GT5CourseMaker.exe [track.gt5track]     open the editor (with that track)
//   --game <folder>                         the GT5 folder (with hdd0 in it), when it isn't next to the program
//   --screenshot <folder>                   pictures of the window in its states, as PNG, then exit; no window opens
//   --selftest <file>                       checks of the game's files and the road maths, written to <file>
//   --only land                             with --selftest: only the roads on the sceneries' land
//   --write-test                            with --selftest: also replace and add tracks, in a temporary copy of the
//                                           --game folder's saves (course and db folders), deleted afterwards
using System;
using System.Diagnostics;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows;

[assembly: AssemblyTitle("GT5 Course Maker")]
[assembly: AssemblyProduct("Gran Turismo 5 PC recompilation")]
[assembly: AssemblyVersion("2.0.0.0")]
[assembly: System.Runtime.Versioning.TargetFramework(".NETFramework,Version=v4.8", FrameworkDisplayName = ".NET Framework 4.8")]

namespace Gt5CourseMaker
{
    static class Program
    {
        public const string Version = "2.0";
        public static bool Pictures;                        // --screenshot: nothing is shown and nothing is kept

        [STAThread]
        static int Main(string[] args)
        {
            string open = null, game = null, shots = null, selftest = null, only = null;
            for (int i = 0; i < args.Length; i++)
            {
                string a = args[i]; bool more = i + 1 < args.Length;
                if (a == "--game" && more) game = args[++i];
                else if (a == "--screenshot" && more) shots = args[++i];
                else if (a == "--only" && more) only = args[++i];                    // with --screenshot: the pictures with this in their name
                else if (a == "--selftest" && more) selftest = args[++i];
                else if (a == "--write-test") SelfTest.WriteToo = true;
                else if (!a.StartsWith("--")) open = a;
            }
            GameStore.Find(game); S.LoadLanguage(GameStore.Gt5Dir);
            if (selftest != null)
            {
                string copy = SelfTest.WriteToo ? SelfTest.UseCopy() : null;
                SelfTest.Only = only; try { string said = SelfTest.Run(); File.WriteAllText(selftest, said, new UTF8Encoding(false)); return said.Contains("FAIL") ? 1 : 0; }
                finally { if (copy != null) try { Directory.Delete(copy, true); } catch { } }
            }
            if (shots != null) { Pictures = Ui.Still = true; try { Shots.Run(shots, only); return 0; } finally { View3D.Close(); } }

            // One Course Maker at a time: a second start brings the open one to the front, with its track.
            bool first;
            using (var one = new Mutex(true, "Local\\GT5CourseMaker", out first))
            {
                if (!first) { if (open != null) try { File.WriteAllText(Prefs.OpenFile, Path.GetFullPath(open), new UTF8Encoding(false)); } catch { } ShowOther(); return 0; }
                var app = new Application { ShutdownMode = ShutdownMode.OnMainWindowClose }; var win = new Win(open);
                app.DispatcherUnhandledException += delegate(object s, System.Windows.Threading.DispatcherUnhandledExceptionEventArgs e) { e.Handled = true; try { win.Shell.Trouble(e.Exception); } catch { } };
                app.Run(win); View3D.Close(); return 0;
            }
        }

        [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
        [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int cmd);
        [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);
        static void ShowOther()
        {
            try
            {
                var self = Process.GetCurrentProcess();
                foreach (var p in Process.GetProcessesByName(self.ProcessName))
                {
                    if (p.Id == self.Id || p.MainWindowHandle == IntPtr.Zero) continue;
                    if (IsIconic(p.MainWindowHandle)) ShowWindow(p.MainWindowHandle, 9);   // SW_RESTORE
                    SetForegroundWindow(p.MainWindowHandle); return;
                }
            }
            catch { }
        }
    }
}
