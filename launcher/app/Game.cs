// Starting the game: everything that has to be right before it, put right without a word where that is possible; the game itself, watched
// while it runs; and how it ended. One line with one button (Trouble) is all a player sees of it, and only when the game can't
// start or stopped by itself.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Diagnostics.Eventing.Reader;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Web.Script.Serialization;
using System.Windows.Threading;

namespace Gt5Launcher
{
    enum GameState { Idle, Preparing, Running }

    // The one line on the Play page: what is wrong, and the button that puts it right.
    class Trouble
    {
        public string Text, Button; public Action Do;
        public Action Away;             // the cross: null when it can't be waved away
        public bool Stops;              // the game can't start while it is there
    }

    class Game
    {
        readonly Hub A;
        Paths P { get { return A.P; } }
        Settings S { get { return A.S; } }
        public GameState State = GameState.Idle;
        public double Part = -1;        // while it prepares: 0 to 1
        public Trouble Line;            // what the last run or the install has to say
        public event Action Changed = delegate { };
        Process prep;
        bool prepDone;
        DateTime runStart;
        RunVerdict told;                // the run Line is about

        public Game(Hub a) { A = a; }
        void Set(GameState s) { State = s; Changed(); }

        // build\SDL2.dll next to gt5.exe: the exe has the Vulkan renderer (GT5's CMakeLists copies it in when it
        // does and removes it when it doesn't).
        public static bool VulkanBuilt(Paths p) { return File.Exists(Path.Combine(Path.GetDirectoryName(p.Exe), "SDL2.dll")); }
        public bool VulkanChosen() { return S.Get("GT5_RENDERER") == "vulkan" && VulkanBuilt(P); }

        public Process Running() { return Running(null); }
        Process Running(List<int> not)
        {
            try
            {
                foreach (var pr in Process.GetProcessesByName("gt5"))
                {
                    if (not != null && not.Contains(pr.Id) || pr.Id == A.Cars.Pass.Child || Lands(pr)) continue;      // (the one that only makes the lists of the cars has no save open)
                    try { if (string.Equals(pr.MainModule.FileName, P.Exe, StringComparison.OrdinalIgnoreCase)) return pr; } catch { }
                }
            }
            catch { }
            return null;
        }
        // The Course Maker's own reading of the disc (coursemaker\Land.cs), a few seconds: not the game either.
        bool Lands(Process pr)
        {
            try { string f = Path.Combine(P.Gt5, "coursemaker", "land", "work", "pass.txt"); return File.Exists(f) && File.ReadAllText(f) == pr.Id + " " + pr.StartTime.ToFileTimeUtc(); } catch { return false; }
        }
        // The game runs, or its start is on the way: nothing may change its files now.
        public bool Up { get { return State == GameState.Running || Running() != null; } }

        // -- what stops a start --
        // Null when the game can start. What can be put right by itself is no trouble (Play does it).
        public Trouble Stopper()
        {
            var v = VersionChange.Read(P);
            if (v != null && v.Stage == "build" && !v.Busy)
                return new Trouble { Text = T.Get("t.version"), Button = T.Get("b.finish"), Stops = true, Do = delegate { A.Version.Unfinished("cut"); } };
            if (Updater.Pending(P) && !File.Exists(P.Exe)) return Half(true);
            if (!File.Exists(P.Exe) || !File.Exists(P.Elf) || (!File.Exists(P.Vol) && !(P.VolInPieces() && File.Exists(P.FixFiles))))
                return new Trouble { Text = T.Get(File.Exists(P.Exe) ? "t.files" : "t.missing"), Button = T.Get("b.install"), Stops = true, Do = Install };
            int cpu = ProblemReport.CpuRefused(P);
            if (cpu == 1) return new Trouble { Text = T.Get("t.cpu"), Button = T.Get("b.build"), Stops = true, Do = delegate { A.Up.Run(null); } };
            if (cpu == 2) return new Trouble { Text = T.Get("t.cpuold"), Stops = true };
            return null;
        }
        // An update that isn't finished. The game of before still starts, as long as it is there: without a way to github.com it is all there is.
        Trouble Half(bool stops) { return new Trouble { Text = T.Get("t.update"), Button = T.Get("b.finish"), Stops = stops, Do = A.Up.Finish }; }
        // The installer beside the launcher: it finds what is missing and goes on from there.
        void Install()
        {
            string f = P.Root == null ? "" : Path.Combine(P.Root, "GT5-Installer.bat");
            try
            {
                if (File.Exists(f)) { Process.Start(new ProcessStartInfo(f) { UseShellExecute = true, WorkingDirectory = P.Root, WindowStyle = ProcessWindowStyle.Hidden }); A.Close(); }
                else Process.Start(new ProcessStartInfo(Hub.Web + "#install") { UseShellExecute = true });
            }
            catch { A.Say(T.Get("e.start")); }
        }
        // The line as it stands: what stops the game first, then the last run.
        public Trouble Now() { return State != GameState.Idle ? (Line != null && (told != null || Line == stays) && State == GameState.Running ? Line : null) : (A.Up.Busy ? null : A.Up.Line ?? Stopper() ?? (Updater.Pending(P) ? Half(false) : null) ?? Line ?? A.Up.Aside); }

        // -- Play --
        // Everything in order, one after the other; each step that takes time comes back here when it is done.
        public void Play()
        {
            if (A.Busy) { A.Say(T.Get("e.busy")); return; }
            A.Cars.Pass.Stop();                                      // the lists of the cars are being made without a window: the game itself makes them too
            if (State == GameState.Running) { Old(); return; }
            if (prep != null) StopPrepare();                         // pressed again while it prepares: start now
            if (Running() != null) { Old(); return; }
            if (SaveProfiles.Unfinished(P)) { A.Saves.FinishSwitch(Play); return; }   // the save first, whole
            if (A.Version.Unfinished("cut")) return;
            if (FinishModChange()) return;
            var stop = Stopper();
            if (stop != null) { A.ShowPlay(); if (stop.Do != null && File.Exists(P.Exe)) stop.Do(); else Changed(); return; }
            if (!File.Exists(P.Vol) && P.VolInPieces()) { JoinVol(); return; }
            A.Lan.Prepare();
            // Every change was written when it was made; this only catches one the file couldn't take then (it was open).
            A.Save();
            if (SaveSync.First(A, Play)) return;
            if (PrepareFirst()) return;
            string bat = P.PlayBat;
            if (A.Party.In)
            {
                if (!A.Party.Ready) { A.Say(T.Get("p.joining")); return; }
                bat = A.Party.Bat();
                if (bat == null) { A.Say(T.Get("e.start")); return; }
            }
            Start(bat);
        }

        // -- a game that still runs --
        [DllImport("user32.dll")] static extern bool IsHungAppWindow(IntPtr h);
        static bool Answers(Process g) { try { g.Refresh(); IntPtr w = g.MainWindowHandle; return w != IntPtr.Zero && !IsHungAppWindow(w); } catch { return false; } }
        static bool Gone(Process g) { try { return g.HasExited; } catch { return false; } }
        Trouble stays;                  // the line about it
        DispatcherTimer look;
        int ended;                      // the one the player had ended: its end is no crash

        // PLAY while a game runs brings it to the front. One that doesn't answer may be closing, and writing its save (12 s at most), or
        // still be starting (a minute): it gets that long. Only then can it be ended, and only by the player.
        void Old()
        {
            var g = Running();
            if (g == null) return;
            if (Answers(g)) { ToFront(); return; }
            if (look != null) { A.Say(T.Get("t.runs")); return; }
            double age = 60;
            try { age = (DateTime.Now - g.StartTime).TotalSeconds; } catch { }
            bool again = State == GameState.Idle;                    // the player wants to play: go on once it is gone. Not after this launcher's own run.
            DateTime until = DateTime.Now.AddSeconds(Math.Max(12, 60 - age));
            A.Say(T.Get("t.runs"));
            look = new DispatcherTimer(DispatcherPriority.Normal) { Interval = TimeSpan.FromMilliseconds(500) };
            look.Tick += delegate
            {
                bool gone = Gone(g), answers = !gone && Answers(g), shown = stays != null && Line == stays;
                if (gone || answers)
                {
                    look.Stop(); look = null;
                    if (shown) { stays = null; Forget(); } else if (gone && again && ended != g.Id) Play(); else if (answers) ToFront();
                    return;
                }
                if (shown || DateTime.Now < until) return;
                if (stays != null) { look.Stop(); look = null; stays = null; return; }        // waved away
                told = null;
                var o = OldGame.Read(P);
                Line = stays = Stays(o != null && o.Id == g.Id && o.CanEnd() ? (Action)delegate { End(g); } : null);
                Changed();
            };
            look.Start();
        }
        Trouble Stays(Action end) { return new Trouble { Text = T.Get("t.runs"), Button = end == null ? null : T.Get("b.endit"), Do = end, Away = Forget }; }
        public void ShowStaysTest() { Line = Stays(delegate { }); Changed(); }
        // Only the very process that gt5.lock names, and only when that is the one the player was told of.
        void End(Process g)
        {
            if (look != null) { look.Stop(); look = null; }
            stays = null; Forget();
            var th = new Thread(delegate ()
            {
                var o = OldGame.Read(P); bool gone = Gone(g), mine = false;
                if (!gone && o != null && o.Id == g.Id) { ended = g.Id; mine = gone = o.End(); }
                A.Later(delegate { if (gone) { if (mine) ProblemReport.Log(P, "play: a game that didn't answer was ended by the player"); Again(0); } else { ended = 0; ProblemReport.Log(P, "play: the game that still runs couldn't be ended"); A.Say(T.Get("t.stays")); } });
            });
            th.IsBackground = true; th.Start();
        }
        // Once this launcher's own watch over it has ended too.
        void Again(int tries) { if (State == GameState.Running && tries < 30) { A.After(300, delegate { Again(tries + 1); }); return; } Play(); }
        void JoinVol()
        {
            long total = 0;
            try { foreach (var f in Directory.GetFiles(Path.GetDirectoryName(P.Vol), Path.GetFileName(P.Vol) + ".666*")) total += new FileInfo(f).Length; } catch { }
            var j = new HelperJob { TitleKey = "j.files", StartKey = "st.join", Script = P.FixFiles, Log = "fix_game_files", DoneFiles = new[] { P.Vol }, WatchPath = P.Vol + ".joining", WatchTotal = total };
            j.Ended = delegate (bool ok) { if (ok) A.Later(Play); };
            A.Run(j);
        }

        // A mod's change that was cut short is put right before Play: an add-on off, then the game starts; a half-installed mod
        // out, and the game waits: a save made with the mod may not load without it. The second time the game starts as it is.
        bool modFixFailed;
        bool FinishModChange()
        {
            string script = Path.Combine(P.Gt5, "scripts", "install_mod.ps1");
            string what = modFixFailed || !File.Exists(script) ? null : A.Mods.CutShort();
            if (what == null) return false;
            bool mod = what == "mod";
            var j = new HelperJob { TitleKey = "j.mod", StartKey = "st.remove", Script = script, Log = "install_mod-finish", DoneKey = mod ? "m.takenout" : null, NoCancel = true, Explain = Mods.AddonWhy };
            if (mod) j.Args.Add("-Remove");
            else { j.Args.Add("-Addon"); j.Args.Add(what); j.Args.Add("-Off"); }
            j.Ended = delegate (bool ok)
            {
                modFixFailed = !ok || A.Mods.CutShort() != null;
                if (ok && !mod) A.Later(Play);
            };
            ProblemReport.Log(P, "mods: a change that was cut short is put right before the game starts (" + what + ")");
            A.Run(j);
            return true;
        }

        // gt5.exe --prepare-shaders before the game. DirectX 12 only: the Vulkan renderer has its own made-ahead list. Only when its
        // stamp says something changed; its words go to GT5\logs\prepare.log. Pressing Play meanwhile starts the game: each shader
        // is saved when it is made, and the next run carries on.
        void StopPrepare()
        {
            var pr = prep;
            prep = null; prepDone = true; Part = -1; Set(GameState.Idle);
            if (pr == null) return;
            try
            {
                if (!pr.HasExited)
                {
                    var k = new ProcessStartInfo("taskkill.exe", "/T /F /PID " + pr.Id) { CreateNoWindow = true, UseShellExecute = false };
                    Process.Start(k).WaitForExit(5000);
                    pr.WaitForExit(5000);
                }
            }
            catch { }
        }
        // Keeps the processors that calculate wrongly out of what is started: the set is inherited.
        void OffBad(Action start)
        {
            Process me = Process.GetCurrentProcess();
            IntPtr was = IntPtr.Zero;
            long good = GoodProcessors();
            if (good != 0) { try { was = me.ProcessorAffinity; me.ProcessorAffinity = new IntPtr(good); } catch { was = IntPtr.Zero; } }
            try { start(); }
            finally { if (was != IntPtr.Zero) { try { me.ProcessorAffinity = was; } catch { } } }
        }
        bool PrepareFirst()
        {
            if (prepDone || VulkanChosen() || S.Get("GT5_PREPARE_SHADERS") == "0" || !PrepareWanted()) return false;
            try
            {
                Directory.CreateDirectory(P.Logs);
                var psi = new ProcessStartInfo("cmd.exe", "/c \"\"" + P.Exe + "\" --prepare-shaders 2>\"" + Path.Combine(P.Logs, "prepare.log") + "\"\"");
                psi.WorkingDirectory = P.Gt5; psi.UseShellExecute = false; psi.CreateNoWindow = true;
                psi.WindowStyle = ProcessWindowStyle.Hidden;
                psi.RedirectStandardOutput = true; psi.StandardOutputEncoding = Encoding.UTF8;
                var pr = new Process { StartInfo = psi, EnableRaisingEvents = true };
                pr.OutputDataReceived += delegate (object s, DataReceivedEventArgs e)
                {
                    if (e.Data == null) return;
                    Match m = JobRunner.ShaderLine.Match(e.Data.Trim());
                    if (!m.Success) return;
                    double n = double.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture), of = double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture);
                    if (of <= 0) return;
                    A.Later(delegate { if (prep == pr) { Part = Math.Min(1, n / of); Changed(); } });
                };
                pr.Exited += delegate { A.Later(delegate { if (prep != pr) return; prep = null; prepDone = true; Part = -1; Set(GameState.Idle); Play(); }); };
                OffBad(delegate { pr.Start(); });
                prep = pr;
                try { pr.PriorityClass = ProcessPriorityClass.BelowNormal; } catch { }
                pr.BeginOutputReadLine();
            }
            catch { prep = null; prepDone = true; return false; }   // it couldn't start: the game starts as before
            Set(GameState.Preparing);
            return true;
        }

        void Start(string bat)
        {
            Process cmd = null, there;
            var not = new List<int>();                              // a game that is there already is not this run's
            while ((there = Running(not)) != null) not.Add(there.Id);
            try
            {
                var psi = new ProcessStartInfo("cmd.exe", "/c \"\"" + bat + "\"\"");
                psi.WorkingDirectory = P.Gt5; psi.UseShellExecute = false; psi.CreateNoWindow = true;
                psi.WindowStyle = ProcessWindowStyle.Hidden; psi.EnvironmentVariables["GT5_SYNCED"] = "1";
                OffBad(delegate { cmd = Process.Start(psi); });
            }
            catch { A.Say(T.Get("e.start")); return; }
            SaveSync.Started();
            Line = null; told = null;                               // a new run: the line was about the one before
            Set(GameState.Running);
            ProblemReport.Log(P, "play: the game is starting" + (VulkanChosen() ? " (Vulkan)" : ""));
            string mode = S.Get("GT5_LAUNCH_WINDOW");
            // The game places its own window when it makes it, on DirectX 12. The Vulkan window doesn't yet.
            bool place = VulkanChosen(), hide = S.Get("GT5_LAUNCHER_HIDE") == "1";
            DateTime start = DateTime.Now;
            runStart = start;
            var th = new Thread(delegate () { Watch(cmd, start, mode, place, hide, not); });
            th.IsBackground = true; th.Start();
        }

        // Its first window, waited for a minute; none when it ends before, also in the moment it is asked (that throws).
        public static IntPtr Window1(Process g)
        {
            try
            {
                for (int i = 0; i < 300 && !g.HasExited; i++)
                {
                    g.Refresh(); IntPtr w = g.MainWindowHandle;
                    if (w != IntPtr.Zero) return w;
                    Thread.Sleep(200);
                }
            }
            catch { }
            return IntPtr.Zero;
        }

        // On a thread of its own from the start to the end of the game.
        void Watch(Process cmd, DateTime start, string mode, bool place, bool hide, List<int> not)
        {
            // The game's report files of this run are the ones written from here on (2 s spare for a FAT drive's clock); older ones
            // are marked as dealt with, so a later look at the last run never takes one of them for this run's.
            DateTime since = start.AddSeconds(-2);
            ProblemReport.MarkOldReports(P, since);
            Process game;
            for (;;)
            {
                game = null;
                for (int i = 0; i < 300 && game == null && !cmd.HasExited; i++) { Thread.Sleep(200); game = Running(not); }
                if (game == null) break;
                // play.bat asks first whether an old game still runs (gt5.exe --alone): neither that one nor the old one is this run's.
                var holds = OldGame.Read(P);
                if (holds == null || holds.Id == game.Id) break;
                not.Add(game.Id);
            }
            if (game != null)
            {
                IntPtr hwnd = Window1(game);
                if (hwnd != IntPtr.Zero)
                {
                    if (hide) A.Later(A.Down);
                    if (place) { Thread.Sleep(600); ApplyWindowMode(hwnd, mode); }
                }
                // Its log every 3 s: a freeze report ([HANG]: no picture for 8 s) puts the line up at once, nothing comes over the
                // game; the game drawing again takes the line away unless the player used it.
                var hang = new HangWatch(Path.Combine(P.Logs, "play.err"));
                try { while (!game.WaitForExit(3000)) { int c = hang.Poll(); if (c != 0) A.Later(delegate { Froze(c > 0); }); } }
                catch { }
            }
            // gt5.exe is play.bat's last command, so cmd's exit code is the game's.
            int code = int.MinValue;
            try { cmd.WaitForExit(); code = cmd.ExitCode; } catch { }
            // The game's own ends: 0 (the player quit), 20 (its graphics couldn't start), 21 (its graphics stopped), 22 (built for
            // another processor) and 23 (an old game stays): for these the game has already said so itself. After 23 its log is still the old game's.
            bool other = code == 23 || game != null && game.Id == ended;
            bool own = other || code == 0 || code == 20 || code == 21 || code == 22 || code == int.MinValue;
            // Any other end is usually in Windows' own records: that goes where a report will carry it, not on the screen.
            string why = own ? null : WindowsSaysWhy(start);
            try
            {
                var tail = "\r\n[launcher] the game ended with exit code " + (code == int.MinValue ? "?" : code.ToString(CultureInfo.InvariantCulture)) + (why != null ? "; Windows says: " + why : "") + "\r\n";
                if (!own || code == 21) File.AppendAllText(Path.Combine(P.Logs, "play.err"), tail);
            }
            catch { }
            RunVerdict v = null;
            double secs = (DateTime.Now - start).TotalSeconds;
            if (!other) try { v = ProblemReport.Classify(P, Path.Combine(P.Logs, "play.err"), code == int.MinValue ? (int?)null : code, secs, since); } catch { }
            ProblemReport.Log(P, "play: the game ended, exit code " + (code == int.MinValue ? "?" : ProblemReport.CodeText(code)) +
                                 string.Format(CultureInfo.InvariantCulture, " after {0:0} s", secs) +
                                 (other ? code == 23 ? ": an old game still runs" : ": ended by the player" : v == null ? "" : ": " + ProblemReport.KindText(v) + (v.Picture ? "" : ", no picture shown") +
                                 (code == 0 && v.Picture && !v.Quit ? ", but nobody asked it to end (no [quit] line in its log)" : "")));
            if (v != null) ProblemReport.LogReports(P, v, "this run");
            A.Later(delegate
            {
                prepDone = false;   // the next Play looks at the shaders' stamp again (settings may have changed)
                State = GameState.Idle;
                if (v != null && v.Kind != RunEnd.Fine && !ProblemReport.Seen(P, v.Key)) Tell(v);
                if (code != 23) A.Front();      // (the old game was just brought there)
                A.Reload();         // the game's own menu (F1) may have changed settings
                if (code != 23) SaveSync.After(A);
                Changed();
            });
        }

        // -- how the last run ended --
        void Tell(RunVerdict v)
        {
            told = v;
            string key, say = StartTrouble.Line(P, v, VulkanChosen(), A.Gpu, out key);
            Line = new Trouble
            {
                Text = say ?? T.Get(v.Kind == RunEnd.Freeze ? "t.froze" : v.Kind == RunEnd.NoStart ? "t.nostart" : v.Kind == RunEnd.Graphics ? "t.graphics" : "t.crash"),
                Button = T.Get(key == "start.vcrt" ? "b.website" : key == "start.modver" ? "tab.mods" : "b.report"),
                Do = delegate
                {
                    if (key == "start.vcrt") Hub.Open("https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist");
                    else if (key == "start.modver") { if (A.Shell != null) A.Shell.Go("mods"); }
                    else A.Report.Make(v);
                },
                Away = delegate { ProblemReport.MarkSeen(P, v); Forget(); }
            };
            Changed();
        }
        public void Forget() { Line = null; told = null; Changed(); }
        void Froze(bool frozen)
        {
            if (State != GameState.Running) return;
            if (frozen)
            {
                if (Line != null) return;
                var v = new RunVerdict { Kind = RunEnd.Freeze, Key = ProblemReport.RunKey(Path.Combine(P.Logs, "play.err")), Since = runStart.AddSeconds(-2) };
                if (!ProblemReport.Seen(P, v.Key)) Tell(v);
            }
            else if (told != null && told.Kind == RunEnd.Freeze && !told.Used) Forget();
        }
        // At start: the last run, when it crashed, froze, lost its graphics or showed nothing in the last three days and its line
        // wasn't waved away or used.
        public void LookBack()
        {
            var th = new Thread(delegate ()
            {
                try
                {
                    string err = Path.Combine(P.Logs, "play.err");
                    if (Updater.Pending(P) || ProblemReport.CpuRefused(P) != 0) return;
                    if (!File.Exists(err) || (DateTime.Now - File.GetLastWriteTime(err)).TotalDays > 3 || Running() != null) return;
                    var v = ProblemReport.LastRun(P);
                    if (v.Kind == RunEnd.Fine || ProblemReport.Seen(P, v.Key)) return;
                    ProblemReport.LogReports(P, v, "the last run, seen at start");
                    A.Later(delegate { if (State == GameState.Idle && Line == null) Tell(v); });
                }
                catch { }
            });
            th.IsBackground = true; th.Start();
        }
        public void ShowTest(RunEnd k) { Tell(new RunVerdict { Kind = k }); }

        // -- the game's window --
        [DllImport("user32.dll")] static extern int GetWindowLong(IntPtr h, int i);
        [DllImport("user32.dll")] static extern int SetWindowLong(IntPtr h, int i, int v);
        [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int w, int hh, uint f);
        [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int cmd);
        [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
        [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);
        const int GWL_STYLE = -16; const int WS_POPUP = unchecked((int)0x80000000); const int WS_VISIBLE = 0x10000000;
        const int WS_OVERLAPPEDWINDOW = 0x00CF0000;
        public void ToFront()
        {
            var g = Running();
            if (g == null) return;
            IntPtr w; try { w = g.MainWindowHandle; } catch { return; }
            if (w == IntPtr.Zero) return;
            if (IsIconic(w)) ShowWindow(w, 9);
            SetForegroundWindow(w);
        }

        // Why Windows ended the game, when it recorded it while the game ran: an Application Error for
        // gt5.exe (the exception and the module it was in) or Microsoft Defender acting on a GT5 file.
        // Null when there's nothing, or the logs can't be read.
        static string WindowsSaysWhy(DateTime since)
        {
            var found = new List<string>();
            long ms = (long)(DateTime.Now - since).TotalMilliseconds + 15000;
            try
            {
                var q = new EventLogQuery("Application", PathType.LogName,
                    "*[System[Provider[@Name='Application Error'] and EventID=1000 and TimeCreated[timediff(@SystemTime) <= " + ms + "]]]");
                using (var r = new EventLogReader(q))
                    for (EventRecord e = r.ReadEvent(); e != null; e = r.ReadEvent())
                        using (e)
                        {
                            var p = e.Properties;
                            if (p.Count < 8 || !string.Equals(Convert.ToString(p[0].Value), "gt5.exe", StringComparison.OrdinalIgnoreCase)) continue;
                            string s = string.Format("gt5.exe crashed with exception 0x{0} in {1} at offset {2}",
                                Convert.ToString(p[6].Value), Convert.ToString(p[3].Value), Convert.ToString(p[7].Value));
                            if (!found.Contains(s)) found.Add(s);
                        }
            }
            catch { }
            try
            {
                var q = new EventLogQuery("Microsoft-Windows-Windows Defender/Operational", PathType.LogName,
                    "*[System[(EventID=1116 or EventID=1117) and TimeCreated[timediff(@SystemTime) <= " + ms + "]]]");
                using (var r = new EventLogReader(q))
                    for (EventRecord e = r.ReadEvent(); e != null; e = r.ReadEvent())
                        using (e)
                        {
                            string d = null;
                            try { d = e.FormatDescription(); } catch { }
                            if (d == null || d.IndexOf("gt5", StringComparison.OrdinalIgnoreCase) < 0) continue;
                            string s = "Microsoft Defender " + (e.Id == 1117 ? "acted on" : "flagged") + " a GT5 file (Windows Security, Protection history)";
                            if (!found.Contains(s)) found.Add(s);
                        }
            }
            catch { }
            return found.Count == 0 ? null : string.Join("; ", found.ToArray());
        }

        void ApplyWindowMode(IntPtr hwnd, string mode)
        {
            try
            {
                if (mode == "max") { ShowWindow(hwnd, 3); return; }   // SW_MAXIMIZE
                if (mode != "borderless") return;
                var scr = Screens.Of(hwnd);
                int style = GetWindowLong(hwnd, GWL_STYLE);
                SetWindowLong(hwnd, GWL_STYLE, (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP | WS_VISIBLE);
                SetWindowPos(hwnd, IntPtr.Zero, scr.X, scr.Y, scr.W, scr.H, 0x0020 | 0x0040);   // FRAMECHANGED | SHOWWINDOW
                SetForegroundWindow(hwnd);
            }
            catch { }
        }

        // Only when something changed since the step last ran: its stamp (GT5\scratch\rsx_shader_cache_v2\prepared.txt,
        // second line, written by gt5.exe --prepare-shaders) names gt5.exe, settings.bat and the shipped shader list by
        // size and time. The same now: nothing to start. No file (a cleared cache, or the game found a new graphics
        // driver and removed it): the step runs.
        bool PrepareWanted()
        {
            try
            {
                string stamp = Path.Combine(P.Gt5, "scratch", "rsx_shader_cache_v2", "prepared.txt");
                if (!File.Exists(stamp)) return true;
                string[] lines = File.ReadAllLines(stamp);
                if (lines.Length < 2) return true;
                var exe = new FileInfo(P.Exe);
                var set = new FileInfo(P.Settings);
                var ship = new FileInfo(Path.Combine(P.Gt5, "shaders", "known_d3d12.lst"));
                string now = string.Format(CultureInfo.InvariantCulture, "launcher {0} {1} {2} {3} {4}",
                    exe.Exists ? (uint)(exe.Length & 0xFFFFFFFF) : 0u, exe.Exists ? exe.LastWriteTimeUtc.ToFileTimeUtc() : 0L,
                    set.Exists ? set.LastWriteTimeUtc.ToFileTimeUtc() : 0L,
                    ship.Exists ? (uint)(ship.Length & 0xFFFFFFFF) : 0u, ship.Exists ? ship.LastWriteTimeUtc.ToFileTimeUtc() : 0L);
                return lines[1].Trim() != now;
            }
            catch { return true; }
        }

        long GoodProcessors()
        {
            try
            {
                string f = Path.Combine(P.Root ?? P.Gt5, ".gt5", "pc-check.json");
                if (!File.Exists(f)) return 0;
                var d = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(File.ReadAllText(f));
                object o;
                int n = Environment.ProcessorCount;
                if (n > 64 || !d.TryGetValue("logical", out o) || Convert.ToInt32(o, CultureInfo.InvariantCulture) != n) return 0;
                string cpu = "";
                try
                {
                    using (var k = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(@"HARDWARE\DESCRIPTION\System\CentralProcessor\0"))
                        if (k != null) cpu = Convert.ToString(k.GetValue("ProcessorNameString")).Trim();
                }
                catch { }
                if (d.TryGetValue("processor", out o) && o != null && cpu != "" && !string.Equals(Convert.ToString(o).Trim(), cpu, StringComparison.OrdinalIgnoreCase)) return 0;
                if (!d.TryGetValue("bad", out o) || o == null) return 0;
                var bad = new List<int>();
                var arr = o as System.Collections.IEnumerable;
                if (arr != null && !(o is string)) foreach (var x in arr) bad.Add(Convert.ToInt32(x, CultureInfo.InvariantCulture));
                else bad.Add(Convert.ToInt32(o, CultureInfo.InvariantCulture));   // ConvertTo-Json writes a list of one as a number
                long mask = 0; int left = 0;
                for (int i = 0; i < n; i++) if (!bad.Contains(i)) { mask |= 1L << i; left++; }
                if (bad.Count == 0 || left < 2) return 0;
                return mask;
            }
            catch { return 0; }
        }

        IntPtr pcWas = IntPtr.Zero;
        public void KeepOffBadProcessors()
        {
            try
            {
                if (Environment.ProcessorCount > 64) return;
                Process me = Process.GetCurrentProcess();
                if (pcWas == IntPtr.Zero) pcWas = me.ProcessorAffinity;
                long was = pcWas.ToInt64(), good = GoodProcessors();
                long want = good == 0 ? was : ((was & good) != 0 ? (was & good) : good);
                if (me.ProcessorAffinity.ToInt64() != want) me.ProcessorAffinity = new IntPtr(want);
            }
            catch { }
        }
    }
}
