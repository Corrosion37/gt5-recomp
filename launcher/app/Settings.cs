// GT5\settings.bat: read, changed by hand meanwhile, written whole.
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
    class Settings
    {
        // The keys this port knows and what they are when nothing is set (SettingsTable, made from GT5/config/settings.toml). The launcher's
        // own come on top: which corrections of older files it has done, and test builds on or off.
        static readonly string[] Mine = { "GT5_LAUNCHER_REV", "GT5_LAUNCHER_TEST" };
        public static string Default(string k)
        {
            foreach (var d in SettingsTable.AlwaysWritten) if (d[0].Equals(k, StringComparison.OrdinalIgnoreCase)) return d[1];
            return "";
        }
        static bool Always(string k) { foreach (var d in SettingsTable.AlwaysWritten) if (d[0].Equals(k, StringComparison.OrdinalIgnoreCase)) return true; return false; }
        static int Place(string k)
        {
            for (int i = 0; i < SettingsTable.Keys.Length; i++) if (SettingsTable.Keys[i].Equals(k, StringComparison.OrdinalIgnoreCase)) return i;
            for (int i = 0; i < Mine.Length; i++) if (Mine[i].Equals(k, StringComparison.OrdinalIgnoreCase)) return 10000 + i;
            return -1;
        }
        // True when there was no settings.bat yet: the launcher's first start on this install.
        public bool Fresh;
        public Dictionary<string, string> V = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        readonly string path;
        const string SpeedMark = "REM Speed";
        // The file's first line and the one over the player's own; the game's menu writes the same two (gt5_settings.c). Older files have more behind OwnMark.
        public const string Head = "REM Settings that differ from the defaults. All of them: docs\\SETTINGS.md";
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
            foreach (var d in SettingsTable.AlwaysWritten) V[d[0]] = d[1];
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
            foreach (var d in SettingsTable.AlwaysWritten) now[d[0]] = d[1];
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
                || t.Equals(Head, StringComparison.OrdinalIgnoreCase)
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
            foreach (var line in Lines(path))
            {
                string t = line.Trim();
                if (t.StartsWith(SpeedMark, StringComparison.OrdinalIgnoreCase)) { speedSection = true; continue; }
                var m = SetLine.Match(line);
                if (!m.Success || m.Groups[2].Value.IndexOf('"') >= 0) { if (own != null && !LauncherLine(t)) own.Add(line.TrimEnd()); continue; }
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

        // UTF-8, as the launcher and the game write it; a file from an editor that saves in the Windows code page keeps its umlauts.
        static string[] Lines(string path)
        {
            byte[] b = File.ReadAllBytes(path);
            bool utf8 = true; try { new UTF8Encoding(false, true).GetString(b); } catch (ArgumentException) { utf8 = b.Length > 1 && (b[0] == 0xFF && b[1] == 0xFE || b[0] == 0xFE && b[1] == 0xFF); }
            var l = new List<string>(); string x;
            using (var r = new StreamReader(new MemoryStream(b), utf8 ? Encoding.UTF8 : Encoding.Default, true)) while ((x = r.ReadLine()) != null) l.Add(x);
            return l.ToArray();
        }

        static bool Managed(string k) { return Place(k) >= 0 || Always(k); }

        // Takes in what was edited by hand since the last read or write: a key the launcher changed keeps
        // the launcher's value, any other key takes the file's, and a line of the player's own that was
        // deleted by hand stays deleted.
        void Merge(Dictionary<string, string> disk)
        {
            if (disk == null) return;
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
                else if (Always(k)) merged[k] = Default(k);
            }
            V = merged;
        }

        Dictionary<string, string> ReadNow(List<string> own)
        {
            for (int i = 0; ; i++)
            {
                try { own.Clear(); return Read(path, own); }
                catch (IOException) { if (i >= 5) throw; }
                Thread.Sleep(40);
            }
        }

        // The whole new file next to the old one, then in its place in one step (as the game's own menu writes it,
        // gt5_settings.c): the PC going off or a full drive while it is written leaves the old settings, not an empty file.
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool MoveFileEx(string from, string to, int flags);
        public static void WriteWhole(string path, string text)
        {
            string tmp = path + "." + Process.GetCurrentProcess().Id + ".tmp";
            try
            {
                using (var f = new FileStream(tmp, FileMode.Create, FileAccess.Write, FileShare.None))
                {
                    byte[] b = new UTF8Encoding(false).GetBytes(text);
                    f.Write(b, 0, b.Length);
                    f.Flush(true);
                }
                for (int i = 0; !MoveFileEx(tmp, path, 1 | 8); i++)   // replace existing, write through
                {
                    if (i >= 5) throw new IOException("couldn't write " + path, new System.ComponentModel.Win32Exception());
                    Thread.Sleep(40);
                }
            }
            catch { try { File.Delete(tmp); } catch { } throw; }
        }

        public string Get(string k) { string v; return V.TryGetValue(k, out v) ? v : ""; }
        public void Set(string k, string v) { V[k] = v ?? ""; }

        // Everything the port knows, in a menu or not, back to how it comes. What isn't a matter of taste stays: the keys, controllers and wheel
        // (each has its own Reset), names and addresses, folders, the launcher's language and notes, and lines nobody here knows.
        static readonly string[] Stays = { "GT5_LAUNCHER_", "GT5_LAN", "GT5_MUSIC", "GT5_CAMERA_PATH", "GT5_TELEMETRY_ADDR", "GT5_DISCORD_APP", "GT5_PHOTO_DIR", "GT5_MENU_LANG",
            "GT5_PARTIES", "GT5_LAP_POST", "GT5_GHOSTS", "GT5_CARS", "PS3_USER_NAME", "PS3_LANG", "PS3_MONITOR", "PS3_KEYS", "PS3_WHEEL_BUTTONS", "PS3_WHEEL_PEDALS", "GT5_SOUND_ORIGINAL" };
        public static bool Resets(string k)
        {
            if (Place(k) < 0 && !Always(k)) return false;
            if (k.EndsWith("_KEY") || k.EndsWith("_DEVICE") || k == "PS3_WHEEL") return false;
            foreach (string s in Stays) if (k == s || (s != "PS3_KEYS" && k.StartsWith(s, StringComparison.OrdinalIgnoreCase))) return false;
            return true;
        }
        public void Reset()
        {
            try { if (File.Exists(path)) File.Copy(path, Path.ChangeExtension(path, ".bak"), true); } catch { }
            foreach (string k in new List<string>(V.Keys)) if (Resets(k)) V[k] = Default(k);
        }
        public void Save()
        {
            // Lines of the player's own that aren't settings (comments, anything else) are kept as written. A file that
            // can't be read now (another program has it open) is not written over: the change goes with the next save.
            var own = new List<string>();
            Merge(File.Exists(path) ? ReadNow(own) : null);
            var sb = new StringBuilder();
            sb.AppendLine("@echo off");
            sb.AppendLine(Head);
            // Only what is set, in the order of the list; then what the player wrote that nobody here knows.
            var keys = new List<string>();
            foreach (var k in V.Keys) if (V[k] != "" || !Managed(k) || Always(k)) keys.Add(k);
            keys.Sort(delegate (string x, string y)
            {
                int i = Place(x), j = Place(y);
                if (i < 0) i = 20000; if (j < 0) j = 20000;
                return i != j ? i.CompareTo(j) : string.Compare(x, y, StringComparison.OrdinalIgnoreCase);
            });
            foreach (var k in keys)
                sb.AppendLine(string.Format("set \"{0}={1}\"", k, V[k].Replace("\"", "")));
            if (own.Count > 0)
            {
                sb.AppendLine(OwnMark);
                foreach (var l in own) sb.AppendLine(l);
            }
            // Frame rate (GT5_SPEED) is read by the game itself now (its half rate, libs\video\rsx_frame_rate.c): no
            // Speed lines after the keys any more. A file that has them from an older launcher loses them here
            // (Read leaves them out), and the game reads such a file without them meanwhile (gt5_settings.c).
            WriteWhole(path, sb.ToString());
            Base = new Dictionary<string, string>(V, StringComparer.OrdinalIgnoreCase);
            stamp = Stamp();
            HasSpeedLines = false;
        }
    }
}
