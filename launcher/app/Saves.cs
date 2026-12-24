// Save profiles and trophies.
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
    // ---- Save profiles (Mods page, Save backups; a line on the Play page): GT5\scripts\save_profiles.py ---------------
    // Several saves side by side ("Main", "Testing"), one in the game at a time. The script makes every change: a switch
    // only renames folders on the same drive, with a journal (save_profiles\switch.json) so that a switch a crash or a
    // power cut stopped is finished at the launcher's next start or before Play. The launcher itself only reads
    // save_profiles\profiles.json, for the Play page's line (shown when there is more than one profile).
    static class SaveProfiles
    {
        public static string Script(Paths P) { return Path.Combine(P.Gt5, "scripts", "save_profiles.py"); }
        public static string Folder(Paths P) { return Path.Combine(P.Gt5, "save_profiles"); }
        public static bool Unfinished(Paths P)
        {
            try { return File.Exists(Path.Combine(Folder(P), "switch.json")); } catch { return false; }
        }
        // The game's own files (the update's EBOOT.BIN, the DLC vouchers, the add-on list) that an older version put aside
        // in a profile with the save while the game has none: the script's "repair" puts them back.
        public static bool GameFilesAside(Paths P)
        {
            try
            {
                if (!Directory.Exists(Folder(P))) return false;
                foreach (string pd in Directory.GetDirectories(Folder(P), "p*"))
                {
                    string ud = Path.Combine(pd, "usrdir");
                    if (!Directory.Exists(ud)) continue;
                    foreach (string t in Directory.GetDirectories(ud))
                    {
                        string live = Path.Combine(P.Gt5, "hdd0", "game", Path.GetFileName(t), "USRDIR");
                        if (!Directory.Exists(live)) continue;
                        if (File.Exists(Path.Combine(t, "EBOOT.BIN")) && !File.Exists(Path.Combine(live, "EBOOT.BIN"))) return true;
                        if (Directory.Exists(Path.Combine(t, "vou")) && !Directory.Exists(Path.Combine(live, "vou"))) return true;
                        // addon_installed.txt, mod_installed.txt (Master Mod): save_backup.game_child's "*_installed.txt"
                        foreach (string f in Directory.GetFiles(t, "*_installed.txt"))
                            if (!File.Exists(Path.Combine(live, Path.GetFileName(f)))) return true;
                    }
                }
            }
            catch { }
            return false;
        }
        // How many profiles there are, and the name of the one in the game (0 and "" before the first one is made).
        public static int Read(Paths P, out string active)
        {
            active = "";
            try
            {
                string f = Path.Combine(Folder(P), "profiles.json");
                if (!File.Exists(f)) return 0;
                var d = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(File.ReadAllText(f, Encoding.UTF8));
                object o;
                var names = d != null && d.TryGetValue("names", out o) ? o as Dictionary<string, object> : null;
                if (names == null) return 0;
                object n;
                if (names.TryGetValue(ModTools.Str(d, "active"), out n) && n != null) active = Convert.ToString(n, CultureInfo.InvariantCulture);
                return names.Count;
            }
            catch { return 0; }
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
                case "ru": return new[] { "TROP_08.SFM" };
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
}
