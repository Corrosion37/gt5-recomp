// Helper scripts, run with no window.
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
        public Func<string, bool, string> Explain;     // (an output line, it worked) -> the text key for the end, or null
        public bool NoCancel;                          // it puts something back: no Cancel, and the launcher closes after it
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
}
