// Updates of the port: what GitHub has, whether it is newer than what is installed, and installing it while the launcher goes on
// (Updating.cs reads how far it is; UpdateWindow.cs is the window older launchers and the installer show for it).
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Net;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Web.Script.Serialization;
using System.Windows.Threading;

namespace Gt5Launcher
{
    class Updater
    {
        readonly Hub A;
        Paths P { get { return A.P; } }
        public event Action Changed = delegate { };
        public string Latest = "";              // the release this install would get
        public string Test = "";                // the newest test build, when it came out after the newest release
        public string Error = "";
        bool releaseIsNewest;                   // on a test build: the release came out after the newest test build
        Dictionary<string, string> chan;
        List<string> pulled = new List<string>(), big = new List<string>();
        int bigMins;

        public Updater(Hub a) { A = a; }

        // The update that was stopped while it converted or built the game (the window closed, the PC went off): the folder already
        // carries the new version's name with the old game in it. update.ps1 leaves a note until the build is done.
        public static bool Pending(Paths p) { return Half(p) != null; }
        // The version it was on its way to, as update.ps1 calls it ("v1.0.2", "test build 71"); null when there is none.
        static string Half(Paths p)
        {
            try
            {
                foreach (string n in new[] { "build-pending.txt", "switch-pending.txt" })
                {
                    string f = Path.Combine(p.Root, ".gt5", n);
                    if (File.Exists(f)) try { return File.ReadAllText(f).Trim(); } catch { return ""; }
                }
            }
            catch { }
            return null;
        }
        // Finish: the same thing again, a test build or the version before. A stopped update to a release goes to the newest one: what came out
        // meanwhile may be what mends it. What was asked for is in .gt5\update-asked.txt from the start to the end of an update.
        string AskedFile { get { return Path.Combine(P.Root, ".gt5", "update-asked.txt"); } }
        public void Finish() { Run(Goal(), true, true); }
        public string Goal()
        {
            string to = Half(P) ?? "", asked = "";
            try { asked = File.ReadAllText(AskedFile).Trim(); } catch { }
            return to.IndexOf("test build", StringComparison.OrdinalIgnoreCase) >= 0 ? "-Test" : asked.StartsWith("-Back") && ReleaseTag.IsMatch(to) ? "-Version " + to : null;
        }

        // -- a player's own changes --
        // Changes to the port's files that don't fit the new version: update.ps1, an older one's too, takes them back and keeps them in
        // backups\my-edits-<time>.patch. One line says so, once (.gt5\edits-told.txt has the newest it was said of).
        public Trouble Aside;
        public void LookAside()
        {
            try
            {
                string dir = Path.Combine(P.Root, "backups"), told = Path.Combine(P.Root, ".gt5", "edits-told.txt"), last = "";
                if (!Directory.Exists(dir)) return;
                foreach (string f in Directory.GetFiles(dir, "my-edits-*.patch")) { string n = Path.GetFileName(f); if (string.CompareOrdinal(n, last) > 0 && new FileInfo(f).Length > 0) last = n; }
                if (last == "") return;
                string was = File.Exists(told) ? File.ReadAllText(told).Trim() : "", at = Path.Combine(dir, last);
                if (string.CompareOrdinal(last, was) <= 0 || was == "" && (DateTime.UtcNow - File.GetLastWriteTimeUtc(at)).TotalDays > 7) return;     // one from long before this launcher
                ShowAside(delegate { try { File.WriteAllText(told, last); } catch { } }, at);
            }
            catch { }
        }
        public void ShowAside(Action seen, string file)
        {
            Action away = delegate { Aside = null; if (seen != null) seen(); Changed(); };
            Aside = new Trouble { Text = T.Get("u.aside"), Button = T.Get("b.folder"), Do = delegate { Outside.Show(file); away(); }, Away = away };
            Changed();
        }

        // -- versions --
        public static int[] Parse(string s)
        {
            var m = Regex.Match(s ?? "", "v?(\\d+)\\.(\\d+)\\.(\\d+)");
            if (!m.Success) return null;
            return new[] { int.Parse(m.Groups[1].Value), int.Parse(m.Groups[2].Value), int.Parse(m.Groups[3].Value) };
        }
        public static bool Newer(string a, string b)   // a newer than b
        {
            var x = Parse(a); var y = Parse(b);
            if (x == null) return false; if (y == null) return true;
            for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] > y[i];
            return false;
        }
        public static string TestNumber(string tag) { return Regex.Replace(tag ?? "", "^test-build-", "", RegexOptions.IgnoreCase); }
        public static bool IsTest(string v) { return (v ?? "").StartsWith("test-build-", StringComparison.OrdinalIgnoreCase); }
        // A version as a player reads it: 1.0.2, Test build 68, Development build abc123; nothing when none is recorded.
        public static string Say(string v)
        {
            if (IsTest(v)) return string.Format(T.Get("v.test"), TestNumber(v));
            if (v.StartsWith("development build")) return T.Get("v.dev") + v.Substring("development build".Length);
            return Regex.IsMatch(v, @"^v\d") ? v.Substring(1) : v;
        }

        // What there is to install: the tag, or "" when this install is up to date. A release taken back (channels.json "pulled")
        // is left for the one the channel gives now. extra: what update.ps1 is told.
        public string Offer(out string extra)
        {
            extra = null;
            string inst = P.InstalledVersion();
            bool on = IsTest(inst), want = A.TestBuilds;
            if (want && Test != "" && !Test.Equals(inst, StringComparison.OrdinalIgnoreCase)) { extra = "-Test"; return Test; }
            if (Latest == "") return "";
            if (on) return releaseIsNewest || !want ? Latest : "";
            return Newer(Latest, inst) || (pulled.Contains(inst) && !Latest.Equals(inst, StringComparison.OrdinalIgnoreCase)) ? Latest : "";
        }
        public string Offer() { string x; return Offer(out x); }
        // The version this install had before, when it can go back to it.
        public string Before()
        {
            bool ready;
            string kept = P.KeptVersion(out ready), inst = P.InstalledVersion();
            return kept != "" && inst != "" && !kept.Equals(inst, StringComparison.OrdinalIgnoreCase) && !Newer(kept, inst) ? kept : "";
        }

        // -- asking GitHub --
        class Found { public string Latest = "", Test = "", Error = ""; public bool ReleaseIsNewest; public Dictionary<string, string> Chan; public List<string> Pulled = new List<string>(), Big = new List<string>(); }

        public void Check()
        {
            var th = new Thread(delegate ()
            {
                var f = Ask(P.Channel());
                int mins = f.Error == "" && bigMins == 0 && IsBig(f.Big, P.InstalledVersion(), f.Latest) ? BigMinutes() : bigMins;
                A.Later(delegate
                {
                    Error = f.Error;
                    if (f.Error == "") { Latest = f.Latest; Test = f.Test; releaseIsNewest = f.ReleaseIsNewest; chan = f.Chan; pulled = f.Pulled; big = f.Big; bigMins = mins; }
                    Changed();
                });
            });
            th.IsBackground = true; th.Start();
        }

        static string Str(Dictionary<string, object> d, string k) { object o; return d.TryGetValue(k, out o) && o != null ? o.ToString() : ""; }
        static Found Ask(string channel)
        {
            var f = new Found();
            string date = "", tdate = "", tag = "", ttag = "", cjson = null;
            try
            {
                ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072;   // TLS 1.2
                using (var wc = new WebClient())
                {
                    wc.Headers[HttpRequestHeader.UserAgent] = "GT5-Launcher";
                    wc.Encoding = Encoding.UTF8;
                    // Newest first: the first release that isn't a pre-release, and the first pre-release (a test build).
                    // GT5_LAUNCHER_RELEASES_FILE (tests): the list from a file instead of GitHub.
                    string fake = Environment.GetEnvironmentVariable("GT5_LAUNCHER_RELEASES_FILE");
                    string json = !string.IsNullOrEmpty(fake) && File.Exists(fake) ? File.ReadAllText(fake, Encoding.UTF8)
                                : wc.DownloadString("https://api.github.com/repos/MormonFTP-hub/gt5-recomp/releases?per_page=12");
                    foreach (var d in new JavaScriptSerializer().Deserialize<List<Dictionary<string, object>>>(json))
                    {
                        object o;
                        if (d.TryGetValue("draft", out o) && o is bool && (bool)o) continue;
                        bool pre = d.TryGetValue("prerelease", out o) && o is bool && (bool)o;
                        string tg = Str(d, "tag_name");
                        if (pre) { if (ttag == "" && IsTest(tg)) { ttag = tg; tdate = Str(d, "published_at"); } }
                        else if (tag == "") { tag = tg; date = Str(d, "published_at"); }
                    }
                    // The update channels: channels.json next to update.ps1 on GitHub's main branch (update.ps1 reads it too).
                    // GT5_LAUNCHER_CHANNELS_FILE (tests): from a file; with only the releases from a file, none is read.
                    string cfake = Environment.GetEnvironmentVariable("GT5_LAUNCHER_CHANNELS_FILE");
                    try
                    {
                        if (!string.IsNullOrEmpty(cfake)) cjson = File.Exists(cfake) ? File.ReadAllText(cfake, Encoding.UTF8) : null;
                        else if (string.IsNullOrEmpty(fake)) cjson = wc.DownloadString("https://raw.githubusercontent.com/MormonFTP-hub/gt5-recomp/main/channels.json");
                    }
                    catch { cjson = null; }
                }
            }
            catch (Exception e) { f.Error = e.Message == "" ? "?" : e.Message; return f; }
            f.Chan = ReadChannels(cjson, f.Pulled);
            f.Big = ReadBig(cjson);
            f.Latest = f.Chan != null ? f.Chan[channel] : tag;
            DateTime when, twhen;
            bool has = DateTime.TryParse(date, CultureInfo.InvariantCulture, DateTimeStyles.AdjustToUniversal, out when);
            bool hasT = DateTime.TryParse(tdate, CultureInfo.InvariantCulture, DateTimeStyles.AdjustToUniversal, out twhen) && ttag != "";
            if (hasT && (!has || twhen > when)) f.Test = ttag;
            f.ReleaseIsNewest = has && (!hasT || when > twhen);
            return f;
        }

        // channels.json: the release each channel gives (one with none of its own gives the next faster one's: stable -> weekly ->
        // test), or null when there is no file or it names no release yet; the releases taken back go into `pulled`.
        public static Dictionary<string, string> ReadChannels(string json, List<string> pulled)
        {
            if (string.IsNullOrEmpty(json)) return null;
            try
            {
                var cj = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(json);
                object o;
                var chs = cj.TryGetValue("channels", out o) ? o as Dictionary<string, object> : null;
                if (chs == null) return null;
                var r = new Dictionary<string, string>();
                foreach (var n in new[] { "test", "weekly", "stable" })
                {
                    object c;
                    var cd = chs.TryGetValue(n, out c) ? c as Dictionary<string, object> : null;
                    string t = cd == null ? "" : Str(cd, "tag").Trim();
                    if (t == "" && n != "test") t = r[n == "weekly" ? "test" : "weekly"];
                    r[n] = t;
                }
                if (r["test"] == "") return null;
                var pl = cj.TryGetValue("pulled", out o) ? o as System.Collections.IEnumerable : null;
                if (pl != null && !(pl is string)) foreach (var x in pl) if (x != null) pulled.Add(x.ToString());
                return r;
            }
            catch { return null; }
        }

        // -- updates that convert and build the whole game again (channels.json "big") --
        static readonly Regex ReleaseTag = new Regex(@"^v\d+\.\d+\.\d+$");
        public static bool IsBig(List<string> tags, string from, string to)
        {
            if (!ReleaseTag.IsMatch(from ?? "") || !ReleaseTag.IsMatch(to ?? "")) return false;
            foreach (string t in tags) if (ReleaseTag.IsMatch(t) && Newer(t, from) != Newer(t, to)) return true;
            return false;
        }
        public static List<string> ReadBig(string json)
        {
            var r = new List<string>();
            try
            {
                object o;
                var l = string.IsNullOrEmpty(json) || !new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(json).TryGetValue("big", out o) ? null : o as System.Collections.IEnumerable;
                if (l != null && !(l is string)) foreach (var x in l) if (x != null) r.Add(x.ToString());
            }
            catch { }
            return r;
        }
        bool IsBigNow(string extra)
        {
            if (extra != null) return false;    // a test build's is only known after the download: the update window asks then
            try   // the version kept on this PC is put back in seconds, not built
            {
                if (File.Exists(P.KeptInfo) && Array.IndexOf(File.ReadAllLines(P.KeptInfo), "version " + Latest) >= 0) return false;
            }
            catch { }
            return IsBig(big, P.InstalledVersion(), Latest);
        }
        // GT5\scripts\update_estimate.py: the minutes a full conversion and build takes on this PC.
        // How long the whole game takes to convert and build here, for the question before a change of the game's version.
        public int Minutes { get { return minutes > 0 ? minutes : bigMins; } }
        int minutes;
        public void WantMinutes()
        {
            if (minutes > 0) return;
            var th = new Thread(delegate () { int m = BigMinutes(); A.Later(delegate { minutes = m; }); }); th.IsBackground = true; th.Start();
        }
        public static string Span(int mins)
        {
            return mins <= 0 ? T.Get("u.long") : string.Format(T.Get("u.mins"), mins < 60 ? string.Format(T.Get("u.min"), mins) : string.Format(T.Get("u.hm"), mins / 60, mins % 60));
        }
        int BigMinutes()
        {
            try
            {
                string py = Path.Combine(P.Root, "venv", "Scripts", "python.exe"), script = Path.Combine(P.Gt5, "scripts", "update_estimate.py");
                if (!File.Exists(py) || !File.Exists(script)) return 0;
                var psi = new ProcessStartInfo(py, "\"" + script + "\" big --always 1") { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, WorkingDirectory = P.Gt5 };
                using (var pr = Process.Start(psi))
                {
                    var m = Regex.Match(pr.StandardOutput.ReadToEnd(), @"GT5_BIG (\d+)");
                    return m.Success ? int.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture) : 0;
                }
            }
            catch { return 0; }
        }

        // -- doing it --
        // update.ps1 runs with no window while the launcher goes on being used; the Play page shows how far it is where the button was. The
        // build puts the new launcher in this one's place (build-launcher.ps1 sets a running one aside), and at the end this one makes way
        // for it, as soon as nothing is open or being typed.
        HelperProcess hp; UpdateSteps steps; DispatcherTimer tick; StreamWriter log; bool ready;
        public Trouble Line;                    // why the last one stopped
        public string From = "";                // the version it began with
        public bool Busy { get { return hp != null || ready; } }
        public double Part { get { return ready ? 1 : steps == null ? 0 : steps.Part(DateTime.Now); } }

        // extra: an update.ps1 option ("-Test", "-Back"), or null for the release. One question, and only for an update that takes long: how
        // long, now or later.
        public void Run(string extra) { Run(extra, false, false); }
        // By the command line, with update.ps1's own words ("-Test", "-Mods"; "-BigOk": the question was asked already).
        public void Asked(string options)
        {
            string s = (" " + options + " ").Replace(" -BigOk ", " ").Trim();
            Run(s == "" ? null : s, (" " + options + " ").Contains(" -BigOk "), false);
        }
        void Run(string extra, bool agreed, bool finish)
        {
            if (A.Look || !A.Free()) return;
            if (!P.Updates()) { Hub.Open(Hub.Web + "/releases/latest"); return; }
            if (!agreed && !Pending(P) && IsBigNow(extra)) { AskBig(extra, bigMins); return; }
            Line = null; From = P.InstalledVersion();
            steps = new UpdateSteps(DateTime.Now);
            var p = new HelperProcess();
            var args = new List<string>((extra ?? "").Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries));
            try
            {
                Directory.CreateDirectory(P.Logs);
                string lp = Path.Combine(P.Logs, "update.log");
                try { if (File.Exists(lp)) File.Copy(lp, Path.Combine(P.Logs, "update.prev.log"), true); } catch { }
                log = new StreamWriter(lp, false, new UTF8Encoding(false)) { AutoFlush = true };
                log.WriteLine("update " + DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture) + ", in " + P.Root);
                log.WriteLine("powershell.exe " + p.CommandLine(P.Update, args));
            }
            catch { }
            // "ask": a long update nobody was asked about stops before it changes anything (exit code 12).
            try { p.Start(P.Update, args, P.Root, new Dictionary<string, string> { { "GT5_BIG", agreed ? "ok" : "ask" } }); }
            catch (Exception e) { Note(e.Message); CloseLog(); A.Say(T.Get("e.start")); return; }
            hp = p; again = extra; finishes = finish;
            if (!finish) try { File.WriteAllText(AskedFile, extra ?? ""); } catch { }
            if (tick == null) { tick = new DispatcherTimer(DispatcherPriority.Normal) { Interval = TimeSpan.FromMilliseconds(200) }; tick.Tick += delegate { Tick(); }; }
            tick.Start();
            Changed();
        }
        string again; bool finishes;
        void AskBig(string extra, int mins)
        {
            string to = extra == null ? Latest : extra == "-Test" ? Test : "";
            A.Shell.Ask(to == "" ? T.Get("b.update") : string.Format(T.Get("u.to"), Say(to)), Span(mins), T.Get("b.update"), T.Get("b.later"), delegate { Run(extra, true, finishes); }, null);
        }
        void Note(string l) { if (log != null) try { log.WriteLine(l); } catch { } }
        void CloseLog() { if (log != null) try { log.Dispose(); } catch { } log = null; }

        void Tick()
        {
            if (ready) { Restart(); return; }
            if (hp == null) { tick.Stop(); return; }
            bool over = hp.Ended;
            foreach (var it in hp.Take()) { if (it.Text == "") continue; Note(it.Text); steps.Line(it.Text, DateTime.Now); }
            if (!over) { Changed(); return; }
            int code = hp.ExitCode;
            Note("update.ps1 ended with exit code " + code);
            hp.Close(); hp = null; CloseLog();
            if (code == 0) try { File.Delete(AskedFile); } catch { }
            // The test build that was half in is gone from GitHub (a release came out after it): the release, then.
            if (code != 0 && finishes && again == "-Test" && steps.NoTest) { tick.Stop(); Run(null, true, true); return; }
            if (code == 0 && !steps.AlreadyOn) { ready = true; Restart(); Changed(); return; }
            tick.Stop();
            if (code == 12 && steps.Big > 0) { Changed(); AskBig(again, steps.Big); return; }
            if (code != 0) Line = Stopped(P, steps);
            A.Reload();
            Changed();
        }
        public Trouble Stopped(Paths p, UpdateSteps s)
        {
            string why = s.Why(); bool half = Pending(p);
            if (half) return new Trouble { Text = T.Get(why), Button = T.Get("b.finish"), Do = Finish, Away = delegate { Line = null; Changed(); } };
            return new Trouble
            {
                Text = T.Get(why) + (why != "up.stop" ? " " + T.Get("up.same") : ""), Button = T.Get("b.log"),
                Do = delegate { Hub.Open(Path.Combine(p.Logs, "update.log")); }, Away = delegate { Line = null; Changed(); }
            };
        }
        void Restart()
        {
            if (A.Work.Busy || A.Game.State != GameState.Idle || !A.Shell.Resting) return;
            tick.Stop();
            Program.Again(A.Shell.At, delegate (string why) { ready = false; ProblemReport.Log(P, "update: the new launcher couldn't be started: " + why); Changed(); }, A.Close, A.IsSmall());
        }
        // The launcher closes: the update ends with it, and Finish goes on with it at the next start.
        public void Kill() { if (hp == null) return; Note("stopped: the launcher was closed"); hp.Stop(); hp = null; CloseLog(); }
    }
}
