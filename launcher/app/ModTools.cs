// Mods as GT5\scripts\mods.py and rpcs3_mods.py know them.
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
    class ModInfo
    {
        public string Name, Description, Switch;
        public bool Default;
        // The Mods page: its folder, where it came from ("rpcs3": an RPCS3 patch, with the patch's own name and authors),
        // whether it changes the game's code (built in) or data (written at start-up), and an RPCS3 patch's settings.
        public string Dir = "", Source = "", Title = "", Author = "";
        public string Folder = "", Version = "";   // its folder's name in GT5\mods (what mod_tool.py knows it by)
        public bool Code, Data;
        public bool Cars;   // "cars": changes car stats (src/gt5_carstats.cpp); shown to other players in LAN play
        public bool Events; // "events": changes numbers of the game's events (src/gt5_modevents.cpp)
        public bool Ours;   // one the port ships or its own windows make
        public bool Files;  // a files folder: replaces files of the game (src/gt5_modfiles.cpp); shown the same way
        public List<ModValue> Values = new List<ModValue>();
    }

    // A setting of an RPCS3 patch made into a mod (rpcs3_mods.py: "values" in mod.json and in its --json list).
    class ModValue
    {
        public string Name = "", Type = "", Min = "", Max = "", Default = "", Value = "";
        public List<string[]> Allowed = new List<string[]>();   // [label, value]: a list to pick from; empty: a number

        public static ModValue From(Dictionary<string, object> d)
        {
            var v = new ModValue { Name = ModTools.Str(d, "name"), Type = ModTools.Str(d, "type"), Min = ModTools.Str(d, "min"),
                                   Max = ModTools.Str(d, "max"), Default = ModTools.Str(d, "default") };
            // mod.json: "value" is the one chosen; the --json list: "value" is the patch's default, "current" the chosen one.
            v.Value = d.ContainsKey("current") ? ModTools.Str(d, "current") : ModTools.Str(d, "value");
            if (v.Default == "") v.Default = ModTools.Str(d, "value");
            object o;
            if (d.TryGetValue("allowed", out o) && o is System.Collections.IEnumerable && !(o is string))
                foreach (object pair in (System.Collections.IEnumerable)o)
                {
                    var l = new List<string>();
                    if (pair is System.Collections.IEnumerable && !(pair is string))
                        foreach (object x in (System.Collections.IEnumerable)pair) l.Add(Convert.ToString(x, CultureInfo.InvariantCulture));
                    if (l.Count == 2) v.Allowed.Add(l.ToArray());
                }
            return v;
        }

        public static List<ModValue> ListFrom(Dictionary<string, object> d)
        {
            var list = new List<ModValue>();
            object o;
            if (d != null && d.TryGetValue("values", out o) && o is System.Collections.IEnumerable && !(o is string))
                foreach (object x in (System.Collections.IEnumerable)o)
                {
                    var vd = x as Dictionary<string, object>;
                    if (vd != null) list.Add(ModValue.From(vd));
                }
            return list;
        }

        // A number the patch takes.
        public bool Good(string s)
        {
            double v, a, b;
            if (!double.TryParse(s.Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out v)) return false;
            return !(double.TryParse(Min, NumberStyles.Float, CultureInfo.InvariantCulture, out a) && v < a || double.TryParse(Max, NumberStyles.Float, CultureInfo.InvariantCulture, out b) && v > b);
        }
        public int Index(string val)
        {
            for (int i = 0; i < Allowed.Count; i++) if (Allowed[i][0] == val || Allowed[i][1] == val) return i;
            return -1;
        }
    }

    // The Mods page's tools: rpcs3_mods.py through the install's own Python (no window, answered on the window's
    // thread), and RPCS3's patch list, fetched from rpcs3.net when the player asks (the same address RPCS3's own patch
    // manager uses; its answer is JSON whose "patch" is patch.yml's text), kept in <install>\downloads\rpcs3.
    static class ModTools
    {
        public const string ListUrl = "https://rpcs3.net/compatibility?patch&api=v1&v=1.2";
        public static string Py(Paths P) { return Path.Combine(P.Root, "venv", "Scripts", "python.exe"); }
        public static string Script(Paths P) { return Path.Combine(P.Gt5, "scripts", "rpcs3_mods.py"); }
        public static string PatchFile(Paths P) { return Path.Combine(P.Root, "downloads", "rpcs3", "patch.yml"); }
        // mod_tool.py: mods as zips and what each mod does on this copy of the game.
        public static string Tool(Paths P) { return Path.Combine(P.Gt5, "scripts", "mod_tool.py"); }
        // The list of objects at k in a script's answer (empty when there is none).
        public static List<Dictionary<string, object>> Rows(Dictionary<string, object> r, string k)
        {
            var list = new List<Dictionary<string, object>>();
            object o;
            if (r != null && r.TryGetValue(k, out o) && o is System.Collections.IEnumerable && !(o is string))
                foreach (object x in (System.Collections.IEnumerable)o) { var d = x as Dictionary<string, object>; if (d != null) list.Add(d); }
            return list;
        }

        public static bool Ready(Paths P, string script) { return File.Exists(script) && File.Exists(Py(P)); }

        // The JSON object a tool printed: over several lines (everything from the first line that opens one), or its last line that is one. Else null.
        public static Dictionary<string, object> Json(string output)
        {
            if (string.IsNullOrEmpty(output)) return null;
            var lines = output.Replace("\r", "").Split('\n');
            int first = Array.FindIndex(lines, delegate (string l) { return l.StartsWith("{"); });
            if (first >= 0) { var all = Object1(string.Join("\n", lines, first, lines.Length - first)); if (all != null) return all; }
            for (int i = lines.Length - 1; i >= 0; i--)
            {
                string l = lines[i].Trim();
                if (!l.StartsWith("{")) continue;
                var one = Object1(l); if (one != null) return one;
            }
            return null;
        }
        static Dictionary<string, object> Object1(string s) { try { return new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.Deserialize<Dictionary<string, object>>(s); } catch { return null; } }

        // What a tool said went wrong, as the words for "why" (prefix + why) when the launcher has them, else its own sentence.
        public static string Why(Dictionary<string, object> r, string prefix, string otherKey, string o, string e)
        {
            string why = Str(r, "why"), text = Str(r, "text");
            if (text == "") text = LastLine(o, e);
            if (why != "" && T.Get(prefix + why) != prefix + why)
                return T.Get(prefix + why).Contains("{0}") ? string.Format(T.Get(prefix + why), text) : T.Get(prefix + why);
            return string.Format(T.Get(otherKey), text);
        }

        public static string Str(Dictionary<string, object> d, string k)
        {
            object o;
            return d != null && d.TryGetValue(k, out o) && o != null ? Convert.ToString(o, CultureInfo.InvariantCulture) : "";
        }
        public static bool True(Dictionary<string, object> d, string k)
        {
            object o;
            return d != null && d.TryGetValue(k, out o) && o is bool && (bool)o;
        }
        // "patches" / "data" in mod.json: {EBOOT SHA-1: [...]}, with something in it.
        public static bool Has(Dictionary<string, object> d, string k)
        {
            object o;
            if (d == null || !d.TryGetValue(k, out o)) return false;
            var m = o as Dictionary<string, object>;
            if (m == null) return false;
            foreach (var kv in m)
            {
                var c = kv.Value as System.Collections.ICollection;
                if (c != null && c.Count > 0) return true;
            }
            return false;
        }

        public static string LastLine(string a, string b)
        {
            foreach (string s in new[] { a, b })
            {
                if (string.IsNullOrEmpty(s)) continue;
                var lines = s.Replace("\r", "").Split('\n');
                for (int i = lines.Length - 1; i >= 0; i--) if (lines[i].Trim() != "") return lines[i].Trim();
            }
            return "?";
        }

        static string Quote(string a)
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

        // (exit code, its output, its errors); -1 when Python couldn't start. Answered on the thread that asked.
        public static void Run(object owner, Paths P, List<string> args, Action<int, string, string> done)
        {
            var ui = SynchronizationContext.Current;
            var t = new Thread(delegate ()
            {
                int code; string o, e;
                Exec(P, args, out code, out o, out e);
                if (ui != null) ui.Post(delegate { done(code, o, e); }, null); else done(code, o, e);
            });
            t.IsBackground = true;
            t.Start();
        }

        // The same, waited for: on a thread of the caller's choosing.
        public static void Exec(Paths P, List<string> args, out int code, out string o, out string e)
        {
            code = -1; o = ""; e = "";
            try
            {
                var q = new List<string>();
                foreach (var a in args) q.Add(Quote(a));
                var si = new ProcessStartInfo(Py(P), string.Join(" ", q.ToArray()))
                {
                    UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true,
                    WorkingDirectory = P.Gt5, StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8
                };
                // Another Python's settings (Anaconda and others set them for everyone) would load that one's libraries.
                si.EnvironmentVariables.Remove("PYTHONHOME"); si.EnvironmentVariables.Remove("PYTHONPATH");
                si.EnvironmentVariables["PYTHONIOENCODING"] = "utf-8";
                using (var pr = Process.Start(si))
                {
                    var err = pr.StandardError.ReadToEndAsync();
                    o = pr.StandardOutput.ReadToEnd();
                    pr.WaitForExit();
                    e = err.Result;
                    code = pr.ExitCode;
                }
            }
            catch (Exception ex) { e = ex.Message; }
        }

        // null when the list arrived, else why not.
        public static string Download(Paths P)
        {
            try
            {
                ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
                string json;
                using (var wc = new WebClient())
                {
                    wc.Encoding = Encoding.UTF8;
                    wc.Headers[HttpRequestHeader.UserAgent] = "GT5Launcher";
                    json = wc.DownloadString(ListUrl);
                }
                var d = new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.Deserialize<Dictionary<string, object>>(json);
                if (Str(d, "return_code") != "0" || !(d["patch"] is string) || ((string)d["patch"]).Length < 100) return "rpcs3.net sent no list";
                string f = PatchFile(P);
                Directory.CreateDirectory(Path.GetDirectoryName(f));
                File.WriteAllText(f + ".part", (string)d["patch"], new UTF8Encoding(false));
                if (File.Exists(f)) File.Delete(f);
                File.Move(f + ".part", f);
                return null;
            }
            catch (Exception e) { return e.Message; }
        }

        // rpcs3_mods.py --add for one patch, with its settings.
        public static List<string> AddArgs(Paths P, string name, Dictionary<string, string> values)
        {
            var a = new List<string> { Script(P), PatchFile(P), "--add", name };
            if (values != null)
                foreach (var kv in values) { a.Add("--set"); a.Add(kv.Key + "=" + kv.Value); }
            return a;
        }
    }
}
