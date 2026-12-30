// One helper script at a time, run with no window (Jobs.cs): what it is doing, how far it is, and how it ended. The strip at the
// bottom of the window, or the PLAY button on the Play page, shows it.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Threading;

namespace Gt5Launcher
{
    class JobRunner
    {
        public static readonly Regex ShaderLine = new Regex(@"^GT5_SHADERS (\d+) (\d+)$");
        static readonly Regex GitLine = new Regex(@"^(remote:\s*)?(Receiving objects|Resolving deltas|Updating files|Checking out files|Counting objects|Compressing objects|Enumerating objects|Unpacking objects):\s+(\d+)%");
        static readonly Regex GitSize = new Regex(@",\s*([\d.]+)\s*(KiB|MiB|GiB)");
        static readonly Regex NinjaLine = new Regex(@"^\[(\d+)/(\d+)\]");
        static readonly Regex BytesLine = new Regex(@"([\d.]+)\s*(MB|MiB)\s*(?:of|/)\s*([\d.]+)\s*(MB|MiB)", RegexOptions.IgnoreCase);
        static readonly Regex FilesLine = new Regex(@"^(\d{1,7}) of (\d{1,7}) files$");    // install_mod.ps1
        static readonly Regex AddProgress = new Regex(@"^GT5_ADD (\w+) (\d+|-) ?(.*)$");
        bool addFmt;       // the script prints GT5_ADD lines: they lead the bar
        string addEnd;     // the words of its last "fail" or "skip" line

        public string Logs, Gt5;   // GT5\logs, and the folder the scripts run in
        HelperJob job;
        HelperProcess hp;
        string phase = "st.start", figure = "";
        bool stopped, cleaning;
        double pct = -1, watchPct = -1;
        readonly List<string> lines = new List<string>();
        readonly string[] live = new string[2];
        StreamWriter log;
        string logPath;
        long watched = -1;
        bool[] watchAlive;
        DispatcherTimer tick;

        // The word for something long that is finished; it stands until the next work, the game's start or its cross.
        string ready = "";
        public string Ready { get { return Busy ? "" : ready; } set { if (ready == value) return; ready = value; Changed(); } }
        public event Action Changed = delegate { };        // its words or its figure
        public event Action<HelperJob, bool, string> Over = delegate { };   // it ended: it worked, and the sentence for it
        public bool Busy { get { return hp != null || cleaning || posed; } }
        // Pictures: as if this were being done (null: nothing), and as if it had ended with these words.
        bool posed;
        public void Pose(HelperJob j) { if (j != null) { job = j; ready = ""; phase = j.StartKey; figure = ""; } posed = j != null; Changed(); }
        public void Pose(string failed) { posed = false; Over(job, false, failed); Changed(); }
        public string Title { get { return job == null ? "" : T.Get(job.TitleKey); } }
        public string Doing
        {
            get
            {
                if (stopped) return T.Get("st.stopping");
                StepBar b = job == null ? null : job.Bar; bool its = b != null && b.Key != null; string n = its ? b.Figure : figure, k = its ? b.Key : phase;
                if (k == "st.buildgame" && job.TitleKey == "j.build") return n;      // the title says it already
                return T.Get(k) + (n == "" ? "" : "  " + n);
            }
        }
        // 0 to 1, or -1 while there is no figure.
        public double Part { get { if (job != null && job.Bar != null) return job.Bar.Part(DateTime.Now); double p = pct >= 0 ? pct : watchPct; return p < 0 ? -1 : p / 100; } }
        public bool CanStop { get { return hp != null && !stopped && job != null && !job.NoCancel; } }
        public string LogPath { get { return logPath; } }
        public string Sentence = "";                       // the last one's end

        public bool Run(HelperJob j)
        {
            if (Busy) return false;
            job = j; ready = ""; phase = j.StartKey; figure = ""; pct = -1; watchPct = -1; stopped = false; addFmt = false; addEnd = null;
            lines.Clear(); live[0] = live[1] = null; watched = -1;
            StartLog();
            hp = new HelperProcess();
            if (log != null) { try { log.WriteLine("powershell.exe " + hp.CommandLine(j.Script, j.Args)); } catch { } }
            try { hp.Start(j.Script, j.Args, Gt5, j.Env); }
            catch (Exception e)
            {
                hp = null;
                AddLine("powershell.exe could not be started: " + e.Message);
                End(false, "e.start");
                return true;
            }
            if (j.WatchPath != null) StartWatch(j.WatchPath);
            if (tick == null) { tick = new DispatcherTimer(DispatcherPriority.Normal) { Interval = TimeSpan.FromMilliseconds(80) }; tick.Tick += delegate { Tick(); }; }
            tick.Start();
            Changed();
            return true;
        }

        public void Cancel()
        {
            if (!CanStop) return;
            stopped = true;
            AddLine("[launcher] stopped by the player");
            hp.Stop();
            Changed();
        }
        // The launcher closes for another reason (Windows shutting down): end the script and all it started.
        public void Kill() { if (hp != null) hp.Stop(); }

        void StartLog()
        {
            CloseLog();
            logPath = null;
            try
            {
                Directory.CreateDirectory(Logs);
                logPath = Path.Combine(Logs, job.Log + ".log");
                log = new StreamWriter(logPath, false, new UTF8Encoding(false));
                log.AutoFlush = true;
                log.WriteLine("GT5 Launcher, " + DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture) + ": " + T.Get(job.TitleKey));
            }
            catch { log = null; }
        }

        void CloseLog()
        {
            if (log == null) return;
            try { log.Dispose(); } catch { }
            log = null;
        }

        void AddLine(string l)
        {
            lines.Add(l);
            if (lines.Count > 5000) lines.RemoveRange(0, 1000);
            if (log != null) { try { log.WriteLine(l); } catch { } }
        }

        void Take(HelperProcess.Item it)
        {
            int s = it.Stream;
            if (it.Kind == 1) { live[s] = it.Text; Parse(it.Text); return; }
            if (it.Kind == 2) { if (live[s] != null) { AddLine(live[s]); live[s] = null; } return; }
            live[s] = null;   // a new line over a progress line: that one is gone, as in a console
            AddLine(it.Text);
            Parse(it.Text);
        }

        void Phase(string key)
        {
            if (phase == key) return;
            phase = key; pct = -1; watchPct = -1; figure = "";
        }

        static string PhaseOf(string step)
        {
            string l = step.ToLowerInvariant();
            if (l.Contains("fetching") || l.Contains("download")) return "st.download";
            if (l.Contains("building gt5") || l.Contains("building the game")) return "st.buildgame";
            if (l.Contains("configure") || l.Contains("turning")) return "st.prepare";
            if (l.Contains("build")) return "st.build";
            if (l.Contains("remov")) return "st.remove";
            return "st.working";
        }

        static double Mb(double v, string unit)
        {
            return unit.StartsWith("G", StringComparison.OrdinalIgnoreCase) ? v * 1024 : unit.StartsWith("K", StringComparison.OrdinalIgnoreCase) ? v / 1024 : v;
        }

        // What the script is doing, from its own output: the "== step" lines the GT5 scripts print, git's progress,
        // the build's [n/m] count, "x MB of y MB".
        void Parse(string text)
        {
            string t = text.Trim();
            if (t.Length == 0) return;
            if (job.Bar != null) job.Bar.Line(t, DateTime.Now);
            // The add scripts' own progress lines (GT5\scripts\addon_common.ps1): the phase, and the whole run's
            // percent, which then leads the bar (git's and the build's own figures only fill in the words).
            Match m = ShaderLine.Match(t);   /* gt5.exe --prepare-shaders */
            if (m.Success)
            {
                double n = double.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture);
                double of = double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture);
                if (of > 0)
                {
                    if (phase != "st.shaders") Phase("st.shaders");
                    pct = Math.Min(100, n * 100 / of);
                    figure = string.Format("{0:N0} / {1:N0}", n, of);
                }
                return;
            }
            m = AddProgress.Match(t);
            if (m.Success)
            {
                addFmt = true;
                string ph = m.Groups[1].Value;
                string key = ph == "fetch" ? "st.download" : ph == "check" ? "st.prepare" : ph == "build" ? "st.build" :
                             ph == "game" ? "st.buildgame" : ph == "remove" ? "st.remove" : ph == "copy" ? "st.copy" : ph == "convert" ? "st.convert" : ph == "verify" ? "st.verify" : null;
                if (key != null && key != phase) { phase = key; figure = ""; }
                if (m.Groups[2].Value != "-") pct = Math.Min(100, double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture));
                if (ph == "copy" || ph == "verify") figure = m.Groups[3].Value.Trim();   // "3.1 / 26.0 GB"
                if (ph == "fail" || ph == "skip") addEnd = m.Groups[3].Value.Trim();
                return;
            }
            if (addFmt)
            {
                m = NinjaLine.Match(t);
                if (m.Success) figure = string.Format("{0:N0} / {1:N0}", double.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture), double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture));
                return;
            }
            m = GitLine.Match(t);
            if (m.Success)
            {
                if (m.Groups[1].Length > 0) { Phase("st.download"); return; }   // the server counting: no figure yet
                string what = m.Groups[2].Value;
                Phase(what == "Receiving objects" || what == "Unpacking objects" ? "st.download" : "st.unpack");
                pct = double.Parse(m.Groups[3].Value, CultureInfo.InvariantCulture);
                Match sz = GitSize.Match(t);
                double v;
                if (sz.Success && double.TryParse(sz.Groups[1].Value, NumberStyles.Float, CultureInfo.InvariantCulture, out v))
                    figure = string.Format(CultureInfo.InvariantCulture, "{0:0} MB", Mb(v, sz.Groups[2].Value));
                return;
            }
            m = NinjaLine.Match(t);
            if (m.Success)
            {
                double n = double.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture), of = double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture);
                if (of > 0)
                {
                    if (phase != "st.build" && phase != "st.buildgame") Phase("st.build");
                    pct = Math.Min(100, n * 100 / of);
                    figure = string.Format("{0:N0} / {1:N0}", n, of);
                }
                return;
            }
            m = BytesLine.Match(t);
            if (m.Success)
            {
                double a, b;
                if (double.TryParse(m.Groups[1].Value, NumberStyles.Float, CultureInfo.InvariantCulture, out a) &&
                    double.TryParse(m.Groups[3].Value, NumberStyles.Float, CultureInfo.InvariantCulture, out b) && b > 0)
                {
                    a = Mb(a, m.Groups[2].Value); b = Mb(b, m.Groups[4].Value);
                    pct = Math.Min(100, a * 100 / b);
                    figure = string.Format(CultureInfo.InvariantCulture, "{0:0} MB", a);
                }
                return;
            }
            m = FilesLine.Match(t);
            if (m.Success)
            {
                pct = Math.Min(100, 100.0 * int.Parse(m.Groups[1].Value) / Math.Max(1, int.Parse(m.Groups[2].Value)));
                return;
            }
            if (t.StartsWith("== ")) { Phase(PhaseOf(t.Substring(3))); return; }
            if (t.StartsWith("Installing ")) { Phase("st.install"); return; }
            if (t.StartsWith("Copying ")) { Phase("st.copy"); return; }
            if (t.IndexOf("joining them", StringComparison.OrdinalIgnoreCase) >= 0) { Phase("st.join"); return; }
        }

        // The size of WatchPath, on a thread of its own once a second (a folder being downloaded into can hold
        // thousands of files).
        void StartWatch(string path)
        {
            var alive = new[] { true };
            watchAlive = alive;
            var th = new Thread(delegate ()
            {
                while (alive[0])
                {
                    Interlocked.Exchange(ref watched, SizeOf(path));
                    Thread.Sleep(1000);
                }
            });
            th.IsBackground = true;
            th.Start();
        }

        static long SizeOf(string path)
        {
            try
            {
                if (File.Exists(path)) return new FileInfo(path).Length;
                if (!Directory.Exists(path)) return -1;
                long n = 0;
                foreach (var f in Directory.GetFiles(path, "*", SearchOption.AllDirectories)) { try { n += new FileInfo(f).Length; } catch { } }
                return n;
            }
            catch { return -1; }
        }

        public void Tick()
        {
            if (hp == null) return;
            foreach (var it in hp.Take()) Take(it);
            if (job.WatchPath != null && pct < 0 && (phase == "st.download" || phase == "st.join"))
            {
                long w = Interlocked.Read(ref watched);
                if (w > 0)
                {
                    figure = string.Format(CultureInfo.InvariantCulture, "{0:0} MB", w / 1048576.0);
                    if (job.WatchTotal > 0) watchPct = Math.Min(100, w * 100.0 / job.WatchTotal);
                }
            }
            if (hp.Ended)
            {
                foreach (var it in hp.Take()) Take(it);
                Finish();
                return;
            }
            Changed();
        }

        void Finish()
        {
            if (watchAlive != null) watchAlive[0] = false;
            for (int s = 0; s < 2; s++) if (live[s] != null) { AddLine(live[s]); live[s] = null; }
            int code = hp.ExitCode;
            hp.Close();
            hp = null;
            AddLine("[launcher] the script ended with exit code " + code + (stopped ? " (stopped)" : ""));
            bool worked;
            if (job.DoneFiles != null)
            {
                int there = 0;
                foreach (var f in job.DoneFiles) if (File.Exists(f)) there++;
                worked = job.DoneWhenGone ? there == 0 : there == job.DoneFiles.Length;
            }
            else worked = code == 0;
            if (worked) { End(true, Explained(true) ?? job.DoneKey); return; }
            if (!stopped) { End(false, Explained(false) ?? ByPhase()); return; }
            // Stopped while downloading: what was half fetched goes, so the next try starts clean.
            string clean = job.CleanOnStop;
            if (clean == null || phase != "st.download" || !Inside(clean, Gt5)) { End(false, ""); return; }
            cleaning = true;
            AddLine("[launcher] removing the part-downloaded " + clean);
            var ui = SynchronizationContext.Current;
            var th = new Thread(delegate ()
            {
                DeleteTree(clean);
                if (ui != null) ui.Post(delegate { cleaning = false; End(false, ""); }, null); else { cleaning = false; End(false, ""); }
            });
            th.IsBackground = true;
            th.Start();
        }

        static bool Inside(string path, string root)
        {
            try
            {
                string p = Path.GetFullPath(path).TrimEnd('\\'), r = Path.GetFullPath(root).TrimEnd('\\') + "\\";
                return p.StartsWith(r, StringComparison.OrdinalIgnoreCase);
            }
            catch { return false; }
        }

        // git leaves its files read-only, which Directory.Delete won't remove; a process that was just ended can
        // hold a file a moment longer.
        static void DeleteTree(string dir)
        {
            for (int tries = 0; tries < 6 && Directory.Exists(dir); tries++)
            {
                try
                {
                    foreach (var f in Directory.GetFiles(dir, "*", SearchOption.AllDirectories)) { try { File.SetAttributes(f, FileAttributes.Normal); } catch { } }
                    Directory.Delete(dir, true);
                }
                catch { Thread.Sleep(500); }
            }
        }

        // The sentence for the end: the job's own reading of the output first, then what the GT5 scripts say
        // when they stop (in their own words, which stay in Details and the log).
        string Explained(bool worked)
        {
            int from = Math.Max(0, lines.Count - 60);
            if (job.Explain != null)
            {
                if (worked) { for (int i = from; i < lines.Count; i++) { string k = job.Explain(lines[i].Trim(), true); if (k != null) return k; } }
                else for (int i = lines.Count - 1; i >= from; i--) { string k = job.Explain(lines[i].Trim(), false); if (k != null) return k; }
            }
            if (worked) return null;
            // The add scripts say why in their last GT5_ADD line (addon_common.ps1).
            switch (addEnd ?? "")
            {
                case "Game running": return "fail.game";
                case "No internet": return "fail.net";
                case "Update first": return "fail.update";
                case "No game build": return "fail.notbuilt";
                case "No compiler": return "fail.tools";
                case "Build failed": return "fail.build";
                case "No NVIDIA RTX card": return "fail.nonvidia";
            }
            for (int i = lines.Count - 1; i >= from; i--)
            {
                string l = lines[i];
                if (Has(l, "The game is running")) return "fail.game";
                if (Has(l, "internet connection") || Has(l, "Could not resolve host") || Has(l, "unable to access") || Has(l, "Failed to connect")) return "fail.net";
                if (Has(l, "update first")) return "fail.update";
                if (Has(l, "no game build")) return "fail.notbuilt";
                if (Has(l, "set up the compiler") || Has(l, "find clang-cl")) return "fail.tools";
                if (Has(l, "Free some space") || Has(l, "not enough space")) return "fail.space";
                if (Has(l, "No NVIDIA graphics card")) return "fail.nonvidia";
            }
            return null;
        }

        static bool Has(string l, string what) { return l.IndexOf(what, StringComparison.OrdinalIgnoreCase) >= 0; }

        string ByPhase()
        {
            if (phase == "st.download") return "fail.net";
            if (phase == "st.build" || phase == "st.buildgame" || phase == "st.prepare") return "fail.build";
            return "fail.other";
        }

        void End(bool good, string sentence)
        {
            CloseLog();
            if (tick != null) tick.Stop();
            var j = job;
            Sentence = string.IsNullOrEmpty(sentence) ? "" : T.Get(sentence);
            Over(j, good, Sentence);
            if (j.Ended != null) j.Ended(good);
            Changed();
        }
    }
}
