// What goes out of the program: Windows' own file windows, the clipboard, Explorer and the browser. A test answers in their place (Test), so
// that nothing opens and nobody's clipboard changes.
using System;
using System.Diagnostics;
using System.IO;
using System.Windows;

namespace Gt5Launcher
{
    static class Outside
    {
        public static Func<string, string, string> Test;       // (open, save, folder, paste, copy or show; which) -> the answer

        // The taskbar's button lights up until the window is looked at; nothing when it is in front.
        [System.Runtime.InteropServices.StructLayout(System.Runtime.InteropServices.LayoutKind.Sequential)] struct Flash { public uint Size; public IntPtr Window; public uint Flags, Count, Timeout; }
        [System.Runtime.InteropServices.DllImport("user32.dll")] static extern bool FlashWindowEx(ref Flash f);
        public static void Light(System.Windows.DependencyObject o)
        {
            var w = o == null || Test != null ? null : Window.GetWindow(o); if (w == null || w.IsActive) return;
            var f = new Flash { Window = new System.Windows.Interop.WindowInteropHelper(w).Handle, Flags = 3 | 12, Count = 3 }; f.Size = (uint)System.Runtime.InteropServices.Marshal.SizeOf(f);
            if (f.Window != IntPtr.Zero) FlashWindowEx(ref f);
        }
        public static bool Copy(string text)
        {
            if (Test != null) { Test("copy", text); return true; }
            try { Clipboard.SetDataObject(text, true); return true; } catch { return false; }
        }
        // A picture: as Windows' own bitmap, and as a PNG for the programs that take one.
        public static bool Copy(System.Windows.Media.Imaging.BitmapSource b, byte[] png)
        {
            if (Test != null) { Test("copy", "picture"); return true; }
            try { var d = new DataObject(); d.SetImage(b); d.SetData("PNG", new MemoryStream(png), false); Clipboard.SetDataObject(d, true); return true; } catch { return false; }
        }
        public static string Paste()
        {
            if (Test != null) return Test("paste", "") ?? "";
            try { return Clipboard.GetText().Trim(); } catch { return ""; }
        }
        // A web page or a file, with whatever opens it on this PC.
        public static bool Open(string what)
        {
            if (Test != null) { Test("show", what); return true; }
            try { Process.Start(new ProcessStartInfo(what) { UseShellExecute = true }); return true; } catch { return false; }
        }
        public static bool Folder(string dir)
        {
            if (Test != null) { Test("show", dir); return true; }
            try { Directory.CreateDirectory(dir); Process.Start("explorer.exe", "\"" + dir + "\""); return true; } catch { return false; }
        }
        // The file, marked in its folder.
        public static void Show(string file)
        {
            if (Test != null) { Test("show", file); return; }
            try { Process.Start("explorer.exe", "/select,\"" + file + "\""); } catch { }
        }
    }
}
