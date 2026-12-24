// An install that was moved to another drive or folder.
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using System;

namespace Gt5Launcher
{
    // What .gt5\moved_from.json and the old folder's .gt5\moved_to.txt say (written by move_install.py).
    static class MovedInstall
    {
        public static string Tool(Paths p) { return Path.Combine(p.Gt5, "scripts", "move_install.py"); }
        public static string Runner(Paths p) { return Path.Combine(p.Gt5, "scripts", "move_install.ps1"); }
        static string From(string root) { return Path.Combine(root, ".gt5", "moved_from.json"); }
        static string Asked(string root) { return Path.Combine(root, ".gt5", "moved_asked.txt"); }

        // The folder this install was moved from while it is still there and says it was moved here; else null.
        public static string Old(string root)
        {
            try
            {
                if (!File.Exists(From(root))) return null;
                // The first few letters are enough ("old" is written first): the list of files after it is long.
                string head;
                using (var r = new StreamReader(From(root), Encoding.UTF8)) { var b = new char[4096]; head = new string(b, 0, r.ReadBlock(b, 0, b.Length)); }
                var m = System.Text.RegularExpressions.Regex.Match(head, "^\\{\"old\": \"((?:[^\"\\\\]|\\\\.)*)\"");
                if (!m.Success) return null;
                string old = System.Text.RegularExpressions.Regex.Unescape(m.Groups[1].Value);
                string to = Path.Combine(old, ".gt5", "moved_to.txt");
                if (!Directory.Exists(Path.Combine(old, "GT5")) || !File.Exists(to)) return null;
                return Same(File.ReadAllText(to, Encoding.UTF8).Trim(), root) && !Same(old, root) ? old : null;
            }
            catch { return null; }
        }
        public static bool Same(string a, string b)
        {
            return string.Equals(Path.GetFullPath(a).TrimEnd('\\'), Path.GetFullPath(b).TrimEnd('\\'), StringComparison.OrdinalIgnoreCase);
        }

        // Asked by itself once; after that it is on the Help page.
        public static bool AskNow(string root) { return Old(root) != null && !File.Exists(Asked(root)); }
        public static void WasAsked(string root) { try { File.WriteAllText(Asked(root), "1"); } catch { } }

        // A chosen folder that holds something (a drive, a games folder): the install gets a folder of its own in it.
        public static string Target(string chosen)
        {
            try
            {
                if (Directory.Exists(chosen) && Directory.GetFileSystemEntries(chosen).Length > 0) return Path.Combine(chosen, "GT5-PC");
                if (Path.GetPathRoot(chosen) == chosen) return Path.Combine(chosen, "GT5-PC");
            }
            catch { }
            return chosen;
        }

        static readonly string[] Known = { "inside", "notempty", "letters", "long", "network", "fat", "nodrive", "unfinished", "space", "differs", "changed", "newer", "gone", "open", "left" };
        // The text key for a reason the script gave.
        public static string Why(string why)
        {
            if (why == "space") return "fail.space";
            if (why == "nopython") return "fail.update";
            if (why == "notmoved") return "move.f.gone";
            return Array.IndexOf(Known, why) >= 0 ? "move.f." + why : "fail.other";
        }
        public static string FromLine(string line) { return line.StartsWith("move: ") ? Why(line.Substring(6).Trim()) : null; }
    }

    // An install folder that was copied or moved by hand: what names the folder it came from names this one again, at the launcher's start and
    // without a word. GT5\scripts\own_folder.ps1 is the same for setup.ps1 and update.ps1 (change both; what is put right stands there).
    // An unchanged folder costs the reading of one small file.
    static class OwnFolder
    {
        const string Python = @"\tools\python";
        public static void Repair(string root)
        {
            try
            {
                root = root.TrimEnd('\\');
                string venv = Path.Combine(root, "venv"), cfg = Path.Combine(venv, "pyvenv.cfg"), own = root + Python;
                if (!File.Exists(cfg)) return;
                string text = File.ReadAllText(cfg);   // Python writes it in UTF-8
                string from = Value(text, "home").TrimEnd('\\'), command = Value(text, "command"), old = null;
                bool foreign = false; int at = command.IndexOf(" -m venv ", StringComparison.Ordinal);
                if (from.Length > Python.Length && from.EndsWith(Python, StringComparison.OrdinalIgnoreCase) && !Is(from, own)) { old = from.Substring(0, from.Length - Python.Length); foreign = true; }
                else if (at >= 0)
                {
                    string made = command.Substring(at + 9).TrimEnd('"'); at = made.IndexOf(":\\", StringComparison.Ordinal);
                    if (at > 0 && made.EndsWith("\\venv", StringComparison.OrdinalIgnoreCase) && !Is(made.Substring(at - 1), venv)) old = made.Substring(at - 1, made.Length - at - 4);
                }
                bool there = from != "" && File.Exists(Path.Combine(from, "python.exe"));
                if (old == null && there) return;
                // An environment that is a link to somewhere else isn't this folder's.
                if ((File.GetAttributes(venv) & FileAttributes.ReparsePoint) != 0) return;
                if (old != null) Files(root, old);
                if (!foreign && there) { Settings.WriteWhole(cfg, Line(text, "command", Renamed(command, old, root))); return; }
                // The Python that went along, when the environment was made for that version (its packages are in venv already).
                if (!File.Exists(Path.Combine(venv, "Scripts", "python.exe")) || !File.Exists(Path.Combine(own, "python.exe"))) return;
                var v = Regex.Match(Value(text, "version") + Value(text, "version_info"), @"^(\d+)\.(\d+)");
                if (v.Success && !File.Exists(Path.Combine(own, "python" + v.Groups[1].Value + v.Groups[2].Value + ".dll"))) return;
                text = Line(text, "home", own); text = Line(text, "executable", own + "\\python.exe");
                Settings.WriteWhole(cfg, Line(text, "command", own + "\\python.exe -m venv " + venv));
            }
            catch { }
        }
        static bool Is(string a, string b) { return string.Equals(a, b, StringComparison.OrdinalIgnoreCase); }
        static string Value(string text, string key)
        {
            foreach (string l in text.Split('\n')) { int i = l.IndexOf('='); if (i > 0 && Is(l.Substring(0, i).Trim(), key)) return l.Substring(i + 1).Trim(); }
            return "";
        }
        static string Line(string text, string key, string value)
        {
            return Regex.Replace(text, @"(?m)^(\s*" + key + @"\s*=[ \t]*)[^\r\n]*", delegate (Match m) { return m.Groups[1].Value + value; });
        }
        // The old folder's name as a whole one, with \ or /, in any letter case. A path that is there in the old folder but not in this one stays.
        static string Renamed(string text, string old, string root)
        {
            foreach (char s in "\\/")
            {
                string to = root.Replace('\\', s);
                text = Regex.Replace(text, "(?i)" + Regex.Escape(old.Replace('\\', s)) + "(?=[\\\\/\"\r\n]|$)([^\"\r\n]*)", delegate (Match m)
                {
                    string now = to + m.Groups[1].Value;
                    return There(m.Value.Trim()) && !There(now.Trim()) ? m.Value : now;
                });
            }
            return text;
        }
        static bool There(string p) { return File.Exists(p) || Directory.Exists(p); }
        static void Files(string root, string old)
        {
            string set = Path.Combine(root, "GT5", "settings.bat"), rec = Path.Combine(root, ".gt5", "toolchain-path.txt");
            try
            {
                if (File.Exists(set)) { Encoding e; string t = Text(set, Encoding.Default, out e), n = Renamed(t, old, root); if (n != t) Settings.WriteWhole(set, n); }
            }
            catch { }
            try
            {
                if (!File.Exists(rec)) return;
                Encoding e; string t = Text(rec, Encoding.GetEncoding(System.Globalization.CultureInfo.CurrentCulture.TextInfo.OEMCodePage), out e), n = Renamed(t, old, root);
                if (n != t && File.Exists(Path.Combine(n.Trim(), "gt5-toolchain.txt"))) File.WriteAllBytes(rec, e.GetBytes(n));
            }
            catch { }
        }
        static string Text(string file, Encoding other, out Encoding e)
        {
            byte[] b = File.ReadAllBytes(file); e = new UTF8Encoding(false, true);
            try { return e.GetString(b); } catch (ArgumentException) { e = other; return e.GetString(b); }
        }
    }

    // "?" > Folders > Move, and the old folder afterwards. move_install.py copies and checks every file; the old folder stays until it is deleted.
    class MoveWork
    {
        readonly Hub A; Paths P { get { return A.P; } }
        public MoveWork(Hub a) { A = a; }
        public bool HasOld { get { return P.Root != null && MovedInstall.Old(P.Root) != null; } }

        bool Can()
        {
            if (!A.Free() || A.Version.Unfinished("cut")) return false;
            if (File.Exists(MovedInstall.Runner(P)) && ModTools.Ready(P, MovedInstall.Tool(P))) return true;
            A.Say(T.Get("t.missing")); return false;
        }
        void Tool(Action<Dictionary<string, object>> then, params string[] args)
        {
            var l = new List<string> { MovedInstall.Tool(P), "--json" }; l.AddRange(args);
            ModTools.Run(null, P, l, delegate (int code, string o, string e) { if (then != null) then(ModTools.Json(o)); });
        }
        public void Move()
        {
            if (!Can()) return;
            string to = Files2.Folder(""); if (to == null) return;
            Check(MovedInstall.Target(to));
        }
        public void Check(string to)
        {
            Tool(delegate (Dictionary<string, object> r)
            {
                if (r == null) { A.Say(T.Get("e.oops")); return; }
                if (!ModTools.True(r, "ok")) { A.Say(T.Get(MovedInstall.Why(ModTools.Str(r, "why")))); return; }
                string there = ModTools.Str(r, "to"); long n; long.TryParse(ModTools.Str(r, "need"), out n);
                A.Shell.Ask(string.Format(T.Get("move.to"), there), string.Format(T.Get("move.gb"), Math.Max(1, (long)Math.Round(n / 1e9))), T.Get("b.move"), T.Get("b.cancel"), delegate { Copy(there); }, null);
            }, "check", to);
        }
        void Copy(string to)
        {
            if (!Can()) return;
            var j = new HelperJob { TitleKey = "j.move", StartKey = "st.prepare", Script = MovedInstall.Runner(P), Log = "move" };
            j.Args.AddRange(new[] { "-What", "copy", "-To", to });
            j.Explain = delegate (string l, bool worked) { return worked ? null : MovedInstall.FromLine(l); };
            j.Ended = delegate (bool ok)
            {
                // Cancel ends the script where it is: what it had copied goes (only a folder that says it is that).
                if (!ok) { if (Directory.Exists(to + ".moving")) Tool(null, "clean", to); return; }
                A.Shell.Ask(string.Format(T.Get("move.there"), to), null, T.Get("b.open"), T.Get("b.later"), delegate { There(to); }, null);
            };
            A.Run(j);
        }
        void There(string to)
        {
            try { Process.Start(new ProcessStartInfo(Path.Combine(to, "GT5Launcher.exe")) { WorkingDirectory = to, UseShellExecute = true }); }
            catch { A.Say(T.Get("e.start")); return; }
            A.Shell.Quit();
        }
        // In the new place: the old folder, once by itself at a start and from then on under Folders.
        public void Old(bool atStart)
        {
            string old = P.Root == null ? null : MovedInstall.Old(P.Root);
            if (old == null || A.Busy || (atStart ? !MovedInstall.AskNow(P.Root) : !Can())) return;
            MovedInstall.WasAsked(P.Root);
            A.Shell.Ask(T.Get("move.old") + "?", old, T.Get("b.delete"), T.Get("b.keep"), delegate
            {
                if (!Can()) return;
                var j = new HelperJob { TitleKey = "j.moveold", StartKey = "st.prepare", Script = MovedInstall.Runner(P), Log = "move_old" };
                j.Args.AddRange(new[] { "-What", "delete-old" });
                j.Explain = delegate (string l, bool worked) { return MovedInstall.FromLine(l); };
                A.Run(j);
            }, null);
        }
    }
}
