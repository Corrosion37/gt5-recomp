// A folder of music in the layout people share.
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
    // A music layout: which folder plays where (the GT5_MUSIC_*_DIR folders and their switches), as a small
    // text file players share WITHOUT any songs. Saving writes each folder relative to the music folder (a folder
    // outside it keeps only its own name, so no path of this PC goes into the file); loading points the settings at
    // those folders inside this PC's music folder, makes them (empty) and turns own music on. Lines:
    //   # GT5 Recomp music layout 1
    //   GT5_MUSIC_RACE_DIR=races
    //   GT5_MUSIC_DEALER_KEEP=1
    // Keys it doesn't know, and values it doesn't take, are left out (counted in the result).
    static class MusicLayout
    {
        public const string Header = "# GT5 Recomp music layout 1";
        public static readonly string[] Folders = {
            "GT5_MUSIC_MENU_DIR", "GT5_MUSIC_RACE_DIR", "GT5_MUSIC_SLIDESHOW_DIR", "GT5_MUSIC_PRERACE_DIR", "GT5_MUSIC_POSTRACE_DIR",
            "GT5_MUSIC_FINISH_DIR", "GT5_MUSIC_DEALER_DIR", "GT5_MUSIC_USEDCAR_DIR", "GT5_MUSIC_GTAUTO_DIR", "GT5_MUSIC_TUNING_DIR",
            "GT5_MUSIC_REWARD_DIR" };
        // switch, the one value it takes ("" = off)
        public static readonly string[][] Switches = {
            new[] { "GT5_MUSIC_SHUFFLE", "1" }, new[] { "GT5_MUSIC_FINISH_AT", "line" },
            new[] { "GT5_MUSIC_DEALER_KEEP", "1" }, new[] { "GT5_MUSIC_USEDCAR_KEEP", "1" }, new[] { "GT5_MUSIC_GTAUTO_KEEP", "1" },
            new[] { "GT5_MUSIC_TUNING_KEEP", "1" }, new[] { "GT5_MUSIC_REWARD_KEEP", "1" } };

        // The music folder as the game finds it: GT5_MUSIC_DIR, or "music"; relative to the GT5 folder.
        public static string Base(string gt5, string musicDir)
        {
            string d = (musicDir ?? "").Trim();
            if (d == "") d = "music";
            try { return Path.GetFullPath(Path.IsPathRooted(d) ? d : Path.Combine(gt5, d)); } catch { return Path.Combine(gt5, "music"); }
        }

        // A folder setting as the layout writes it: relative to the music folder, else its own name only.
        public static string Relative(string gt5, string musicBase, string value, out bool outside)
        {
            outside = false;
            string v = (value ?? "").Trim();
            if (v == "") return "";
            string full;
            try { full = Path.GetFullPath(Path.IsPathRooted(v) ? v : Path.Combine(gt5, v)).TrimEnd('\\'); } catch { full = v; }
            string b = musicBase.TrimEnd('\\') + "\\";
            if (full.StartsWith(b, StringComparison.OrdinalIgnoreCase)) return full.Substring(b.Length);
            if (string.Equals(full, musicBase.TrimEnd('\\'), StringComparison.OrdinalIgnoreCase)) return "";
            outside = true;
            return Path.GetFileName(full);
        }

        // A folder name from a layout made safe: its parts below the music folder only (no drive, no "..", no characters
        // Windows doesn't take in a name). "" = none.
        public static string Clean(string v)
        {
            var parts = new List<string>();
            foreach (string raw in (v ?? "").Replace('/', '\\').Split('\\'))
            {
                string s = raw.Trim().TrimEnd('.');
                if (s == "" || s == "." || s == ".." || s.Contains(":")) continue;
                if (s.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0) continue;
                parts.Add(s);
            }
            return parts.Count > 4 ? string.Join("\\", parts.GetRange(parts.Count - 4, 4).ToArray()) : string.Join("\\", parts.ToArray());
        }

        public static string Text(Func<string, string> get, string gt5, out int outsideCount)
        {
            outsideCount = 0;
            string musicBase = Base(gt5, get("GT5_MUSIC_DIR"));
            var sb = new StringBuilder();
            sb.Append(Header).Append("\r\n");
            sb.Append("# Which folder of your own music plays where in GT5 Recomp. No songs are in this file:\r\n");
            sb.Append("# load it in the launcher (Settings > Game > Music folders > Import) and put your music in the folders it makes.\r\n");
            foreach (string k in Folders)
            {
                bool outside;
                string r = Relative(gt5, musicBase, get(k), out outside);
                if (outside) outsideCount++;
                sb.Append(k).Append('=').Append(r).Append("\r\n");
            }
            foreach (var s in Switches) sb.Append(s[0]).Append('=').Append(get(s[0]) == s[1] ? s[1] : "").Append("\r\n");
            return sb.ToString();
        }

        public class Loaded { public int Folders, Switches, Skipped; public List<string> Made = new List<string>(); public bool Ok; }

        // Reads a layout into the settings (set), relative to the music folder as GT5_MUSIC_DIR names it (kept as the
        // player wrote it: relative stays relative). Makes the folders. Not a layout (no header line): nothing changes.
        public static Loaded Apply(string text, Func<string, string> get, Action<string, string> set, string gt5)
        {
            var res = new Loaded();
            var lines = (text ?? "").Replace("\r\n", "\n").Split('\n');
            bool header = false;
            foreach (string l in lines) if (l.Trim().StartsWith("# GT5 Recomp music layout", StringComparison.OrdinalIgnoreCase)) { header = true; break; }
            if (!header) return res;
            var want = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            foreach (string raw in lines)
            {
                string l = raw.Trim();
                if (l == "" || l.StartsWith("#")) continue;
                int eq = l.IndexOf('=');
                if (eq <= 0) { res.Skipped++; continue; }
                want[l.Substring(0, eq).Trim()] = l.Substring(eq + 1).Trim().Trim('"');
            }
            string dirSetting = (get("GT5_MUSIC_DIR") ?? "").Trim();
            string settingBase = dirSetting == "" ? "music" : dirSetting.TrimEnd('\\', '/');
            string musicBase = Base(gt5, dirSetting);
            foreach (var kv in want)
            {
                if (Array.IndexOf(Folders, kv.Key.ToUpperInvariant()) >= 0)
                {
                    string name = Clean(kv.Value);
                    set(kv.Key.ToUpperInvariant(), name == "" ? "" : settingBase + "\\" + name);
                    res.Folders++;
                    if (name != "")
                    {
                        try { Directory.CreateDirectory(Path.Combine(musicBase, name)); if (!res.Made.Contains(name)) res.Made.Add(name); } catch { }
                    }
                    continue;
                }
                string[] sw = null;
                foreach (var s in Switches) if (string.Equals(s[0], kv.Key, StringComparison.OrdinalIgnoreCase)) sw = s;
                if (sw != null && (kv.Value == "" || kv.Value == sw[1])) { set(sw[0], kv.Value); res.Switches++; continue; }
                res.Skipped++;
            }
            if (res.Folders + res.Switches > 0)
            {
                set("GT5_MUSIC", "1");
                try { Directory.CreateDirectory(musicBase); } catch { }
                res.Ok = true;
            }
            return res;
        }
    }
}
