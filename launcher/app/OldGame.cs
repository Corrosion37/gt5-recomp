// The game that has this install's files, as it says itself in GT5\hdd1\gt5.lock (src/gt5_onegame.c): "<process id> <start time>" and, on the next
// line, its program's path. The file is there exactly as long as that process.
using System;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

namespace Gt5Launcher
{
    class OldGame
    {
        [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenProcess(uint access, bool inherit, int id);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool QueryFullProcessImageNameW(IntPtr h, uint flags, StringBuilder name, ref int size);
        [DllImport("kernel32.dll", SetLastError = true)] static extern bool GetProcessTimes(IntPtr h, out long made, out long ended, out long kernel, out long user);
        [DllImport("kernel32.dll", SetLastError = true)] static extern bool TerminateProcess(IntPtr h, uint code);
        [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr h, uint ms);
        [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);

        public int Id; public long Made; public string Program = "";
        // null: no such file, or not one the game wrote.
        public static OldGame Read(Paths p)
        {
            try
            {
                using (var f = new FileStream(Path.Combine(p.Gt5, "hdd1", "gt5.lock"), FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
                using (var r = new StreamReader(f, new UTF8Encoding(false)))
                {
                    var o = new OldGame(); string[] w = (r.ReadLine() ?? "").Trim().Split(' ');
                    if (!int.TryParse(w[0], NumberStyles.None, CultureInfo.InvariantCulture, out o.Id) || o.Id <= 0) return null;
                    if (w.Length > 1) long.TryParse(w[1], NumberStyles.None, CultureInfo.InvariantCulture, out o.Made);
                    o.Program = (r.ReadLine() ?? "").Trim();
                    return o;
                }
            }
            catch { return null; }
        }

        // The very process the file names: opened first, then its program's path and its start time compared, all on the one handle. Zero: it is another.
        IntPtr Open()
        {
            if (Made == 0 || Program == "") return IntPtr.Zero;
            IntPtr h = OpenProcess(0x1000 | 0x0001 | 0x00100000, false, Id);      // QUERY_LIMITED_INFORMATION, TERMINATE, SYNCHRONIZE
            if (h == IntPtr.Zero) return h;
            var b = new StringBuilder(32768); int n = b.Capacity; long made, x, y, z;
            if (QueryFullProcessImageNameW(h, 0, b, ref n) && string.Equals(b.ToString(), Program, StringComparison.OrdinalIgnoreCase) && GetProcessTimes(h, out made, out x, out y, out z) && made == Made) return h;
            CloseHandle(h);
            return IntPtr.Zero;
        }
        public bool CanEnd() { IntPtr h = Open(); if (h == IntPtr.Zero) return false; CloseHandle(h); return true; }
        // Ends that process and nothing else. 23: the game's own exit code for it (play.bat hands it on).
        public bool End()
        {
            IntPtr h = Open();
            if (h == IntPtr.Zero) return false;
            try { return WaitForSingleObject(h, 0) == 0 || TerminateProcess(h, 23) && WaitForSingleObject(h, 10000) == 0; }
            finally { CloseHandle(h); }
        }
    }
}
