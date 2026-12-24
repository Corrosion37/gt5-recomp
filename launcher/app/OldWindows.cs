// Windows' own folder window, which is a Windows Forms one: laid out for 100 % and drawn by Windows at the screen's scale.
using System;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace Gt5Launcher
{
    static class OldWindows
    {
        [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr c);
        static bool begun;
        public static void Begin()
        {
            try { SetThreadDpiAwarenessContext(new IntPtr(-5)); } catch { }
            if (begun) return;
            begun = true;
            Application.EnableVisualStyles();
            try { Application.SetCompatibleTextRenderingDefault(false); } catch { }
        }
        public static void End() { try { SetThreadDpiAwarenessContext(new IntPtr(-4)); } catch { } }
    }
}
