// GT5 Course Maker: where the program keeps its own things: the window's place and choices (settings.txt) and the player's
// tracks (tracks\<number>.gt5track), in %APPDATA%\GT5 Course Maker. A track in work is written there by itself.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Windows;

namespace Gt5CourseMaker
{
    class Prefs
    {
        readonly string file; readonly Dictionary<string, string> v = new Dictionary<string, string>();
        public static string Dir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "GT5 Course Maker");
        public static string OpenFile { get { return Path.Combine(Dir, "open.txt"); } }      // a second start leaves the track to open here
        public Prefs(string path) { file = path; }
        public static Prefs Load()
        {
            var s = new Prefs(Path.Combine(Dir, "settings.txt"));
            try { if (File.Exists(s.file)) foreach (var line in File.ReadAllLines(s.file, Encoding.UTF8)) { int i = line.IndexOf('='); if (i > 0) s.v[line.Substring(0, i).Trim()] = line.Substring(i + 1); } } catch { }
            return s;
        }
        public void Save()
        {
            if (file == null) return;
            try { Directory.CreateDirectory(Path.GetDirectoryName(file)); var sb = new StringBuilder(); foreach (var kv in v) sb.Append(kv.Key).Append('=').Append(kv.Value).Append("\r\n"); File.WriteAllText(file, sb.ToString(), new UTF8Encoding(false)); } catch { }
        }
        public string Get(string k, string def) { string s; return v.TryGetValue(k, out s) ? s : def; }
        public void Set(string k, string val) { v[k] = val ?? ""; }
        double Num(string k) { double d; return double.TryParse(Get(k, ""), NumberStyles.Float, CultureInfo.InvariantCulture, out d) ? d : double.NaN; }

        // The window where it was, if that place is still on a screen. ("w2." = this window's units, the older version's were dots.)
        public void Apply(Window w)
        {
            double sw = SystemParameters.WorkArea.Width, sh = SystemParameters.WorkArea.Height; w.MinWidth = Math.Min(1000, sw); w.MinHeight = Math.Min(620, sh); w.Width = Math.Min(1440, sw); w.Height = Math.Min(880, sh); w.WindowStartupLocation = WindowStartupLocation.CenterScreen;
            if (sw < 1440 || sh < 860) w.WindowState = WindowState.Maximized;
            double x = Num("w2.x"), y = Num("w2.y"), a = Num("w2.w"), b = Num("w2.h"); if (double.IsNaN(x + y + a + b) || a < 600 || b < 400) return;
            var all = new Rect(SystemParameters.VirtualScreenLeft, SystemParameters.VirtualScreenTop, SystemParameters.VirtualScreenWidth, SystemParameters.VirtualScreenHeight); if (!all.Contains(new Point(x + a / 2, y + 20))) return;
            w.WindowStartupLocation = WindowStartupLocation.Manual; w.Left = x; w.Top = y; w.Width = a; w.Height = b; w.WindowState = Get("w2.max", "0") == "1" ? WindowState.Maximized : WindowState.Normal;
        }
        public void Remember(Window w)
        {
            var r = w.WindowState == WindowState.Normal ? new Rect(w.Left, w.Top, w.Width, w.Height) : w.RestoreBounds; if (r.IsEmpty) return; var c = CultureInfo.InvariantCulture;
            Set("w2.x", r.X.ToString("0", c)); Set("w2.y", r.Y.ToString("0", c)); Set("w2.w", r.Width.ToString("0", c)); Set("w2.h", r.Height.ToString("0", c)); Set("w2.max", w.WindowState == WindowState.Maximized ? "1" : "0");
        }
        // Tracks saved by the older version, wherever they are: copied to the others once.
        public List<string> OldRecent() { var l = new List<string>(); foreach (var s in Get("recent", "").Split('|')) if (s.Trim() != "") l.Add(s); return l; }
    }

    // A player's track on the start screen.
    class Kept { public string File, Title = ""; public TrackProject P; public DateTime When; public GameFolder Folder; public GameTrack Track; }

    static class Library
    {
        public static string Dir = Path.Combine(Prefs.Dir, "tracks");
        public static string NewFile() { Directory.CreateDirectory(Dir); for (int i = 1; ; i++) { string f = Path.Combine(Dir, i.ToString("0000") + ".gt5track"); if (!File.Exists(f)) return f; } }
        public static void Write(string file, TrackProject p)
        {
            string t = file + ".tmp"; File.WriteAllText(t, p.ToJson(p.Road == null ? null : TrackStats.Of(p.Road)), new UTF8Encoding(false)); if (File.Exists(file)) File.Replace(t, file, null); else File.Move(t, file);
        }
        public static List<Kept> All()
        {
            var l = new List<Kept>(); if (!Directory.Exists(Dir)) return l;
            foreach (var f in new DirectoryInfo(Dir).GetFiles("*.gt5track")) try { var p = TrackProject.FromJson(File.ReadAllText(f.FullName, Encoding.UTF8)); l.Add(new Kept { File = f.FullName, Title = p.Title, P = p, When = f.LastWriteTime }); } catch { }
            l.Sort(delegate(Kept a, Kept b) { return b.When.CompareTo(a.When); }); return l;
        }
        public static List<Kept> InGame()
        {
            var l = new List<Kept>(); foreach (var f in GameStore.Folders()) foreach (var t in GameStore.Tracks(f)) try { var p = PwyFormat.Read(t.Pwy); l.Add(new Kept { Folder = f, Track = t, Title = p.Title, P = p, When = t.When }); } catch { }
            return l;
        }
        public static void TakeOld(Prefs prefs)
        {
            if (prefs.Get("old.taken", "") == "1") return; prefs.Set("old.taken", "1"); var all = prefs.OldRecent(); all.Reverse();
            foreach (var f in all) try { if (File.Exists(f)) Write(NewFile(), Reader.Any(f)); } catch { }
            prefs.Save();
        }
    }

    // Any kind of track file.
    static class Reader
    {
        public static TrackProject Any(string file)
        {
            string e = Path.GetExtension(file).ToLowerInvariant();
            if (e == ".pwy") return PwyFormat.Read(file);
            if (e == ".zip") return TrackZip.Read(file);
            return TrackProject.FromJson(File.ReadAllText(file, Encoding.UTF8));
        }
    }
}
