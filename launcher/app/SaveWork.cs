// The saves. GT5\scripts does all of the work on them (save_profiles, save_backup, save_import, save_edit, car_share, career_tool, ghosts) and
// keeps a backup of what it changes; here they are only called, one at a time, never while the game runs on the save.
using System;
using System.Collections.Generic;
using System.IO;
using System.Text.RegularExpressions;

namespace Gt5Launcher
{
    // What a script said.
    class Answer
    {
        public bool Ok; public string Why = "", Text = "";              // Why: its short word for what went wrong; Text: its sentence, for the log
        public Dictionary<string, object> R = new Dictionary<string, object>();
    }

    class SaveWork
    {
        readonly Hub A;
        Paths P { get { return A.P; } }
        public event Action Changed = delegate { };                     // a save was written, or another one is in the game
        int writing;
        public bool Busy { get { return writing > 0; } }
        Dictionary<string, object> canned; public readonly List<string> Asked = new List<string>();     // (what was asked in a test)
        public SaveWork(Hub a) { A = a; }

        // A switch a crash or a power cut stopped half-way (save_profiles\switch.json): finished at the launcher's start and before Play
        // (then: what to do once it is done). Never while the game runs on it.
        public void FinishSwitch(Action then)
        {
            if (!SaveProfiles.Unfinished(P) && !(then == null && SaveProfiles.GameFilesAside(P))) { if (then != null) then(); return; }
            if (A.Game.Up || !ModTools.Ready(P, SaveProfiles.Script(P))) { A.Say(T.Get("fail.game")); return; }
            Change("save_profiles.py", new[] { "repair" }, delegate (Answer a)
            {
                string kept = ModTools.Str(a.R, "kept");
                ProblemReport.Log(P, "save profiles: put right" + (kept != "" ? " (something in the way kept in " + kept + ")" : ""));
                if (then != null) then();
            }, null);
        }

        // GT5_LAUNCHER_REAL=1: the pictures (--screenshot) with this install's own answers, for what only reads.
        static readonly bool Real = Environment.GetEnvironmentVariable("GT5_LAUNCHER_REAL") == "1";

        // Asks one of them something. The answer always comes, later.
        public void Ask(string script, IList<string> args, Action<Answer> done)
        {
            if (A.Look && !(Real && args.Count > 0 && Array.IndexOf(new[] { "list", "courses", "profiles", "show", "garage", "cars", "colours", "drivers", "licences", "progress", "used-cars", "places", "read", "results", "drift" }, args[0]) >= 0)) { Answer c = Canned(script, args); A.Later(delegate { done(c); }); return; }
            string file = A.Script(script);
            if (!ModTools.Ready(P, file)) { A.Later(delegate { done(new Answer { Why = "tool", Text = script + " or Python isn't there" }); }); return; }
            bool ghosts = script == "ghosts.py" || script == "ghostrace.py";
            var l = new List<string> { file }; l.AddRange(args);
            if (ghosts) { string id; Tracks.Usr(A, out id); l.InsertRange(1, new[] { "--save", Path.Combine(P.Gt5, "hdd0", "game") }); if (!string.IsNullOrEmpty(id)) l.InsertRange(3, new[] { "--title-id", id }); }
            // "--": a name is in it, which may look like a switch ("-Testing-"). Before the command, the scripts take it nowhere else.
            else if (l.Remove("--")) l.InsertRange(1, new[] { "--json", "--" });
            else l.Add("--json");
            Action<int, string, string> said = delegate (int code, string o, string e)
            {
                var r = ModTools.Json(o); var a = new Answer { R = r ?? new Dictionary<string, object>() };
                a.Ok = code == 0 && (ghosts || (r != null && (ModTools.True(r, "ok") || !r.ContainsKey("ok"))));
                if (!a.Ok)
                {
                    a.Text = r != null && ModTools.Str(r, "text") != "" ? ModTools.Str(r, "text") : ModTools.LastLine(o, e);
                    a.Why = r != null ? ModTools.Str(r, "why") : ghosts ? OfGhosts(a.Text) : "error";
                    // Saves of two releases side by side: the one of the game that is here.
                    string id;
                    if (a.Why == "many" && !args.Contains("--title-id") && Tracks.Usr(A, out id) != null) { var again = new List<string>(args); again.Add("--title-id"); again.Add(id); Ask(script, again, done); return; }
                    ProblemReport.Log(P, script + " " + (args.Count > 0 ? args[0] : "") + ": " + a.Why + ": " + a.Text);
                }
                done(a);
            };
            if (A.Look) { int code; string o, e; ModTools.Exec(P, l, out code, out o, out e); A.Later(delegate { said(code, o, e); }); } else ModTools.Run(null, P, l, said);
        }

        // The same for something that writes: not while the game runs or something else is at work; what went wrong is one line. no: it wasn't done.
        public void Change(string script, IList<string> args, Action<Answer> ok, Action no) { Change(script, args, ok, no, null); }
        // not: an answer that is dealt with (true).
        public void Change(string script, IList<string> args, Action<Answer> ok, Action no, Func<Answer, bool> not)
        {
            if (!A.Look && !A.Free()) { if (no != null) no(); return; }
            writing++;
            Ask(script, args, delegate (Answer a)
            {
                writing--;
                if (a.Ok) { if (ok != null) ok(a); }
                else if (not == null || !not(a)) { if (a.Why != "look") A.Say(Line(a)); if (no != null) no(); }
                Changed(); Quiet();
            });
        }
        // Once nothing is being written any more.
        Action then;
        public void Then(Action a) { if (!Busy) a(); else then = a; }
        void Quiet() { if (Busy || then == null) return; var a = then; then = null; a(); }

        // What went wrong, in one line. Nothing of the save has changed then; the scripts see to that.
        public static string Line(Answer a)
        {
            switch (a.Why)
            {
                case "game": return T.Get("fail.game");
                case "nosave": return T.Get("sv.none");
                case "backup": return T.Get("save.nobackup");
                case "busy": return T.Get("e.busy");
                case "tool": return T.Get("t.missing");
                case "half": case "in_use": case "last": case "full": case "server": case "refused": case "code": case "file": case "release": case "taken": case "name": case "space":
                case "notbackup": case "othergame": case "cars": case "nolicences": case "nothere": case "again": case "missing": case "course":
                    return T.Get("sv.f." + a.Why);
                case "nolist": case "horn": return T.Get("trk.nodata");
                case "changed": case "differs": return T.Get("sv.f.rpcs3");
                case "nothing": case "other_car": return T.Get("sv.f.nothere");
                case "title": case "newer": case "mod": case "unread": case "ps3": return T.Get("sv.i." + a.Why);
            }
            return T.Get("sv.f.save") + " " + T.Get("up.same");
        }
        // ghosts.py and ghostrace.py have sentences only.
        static string OfGhosts(string t)
        {
            foreach (var p in new[] { new[] { "GT5 is running", "game" }, new[] { "service answered", "refused" }, new[] { "Could not reach|service", "server" }, new[] { "6 letters|has this code", "code" }, new[] { "already in the save", "again" },
                                      new[] { "a course this game", "course" }, new[] { "driven on game version", "release" }, new[] { "ghost file|to be a ghost|not a GT5 replay|Cannot read", "file" },
                                      new[] { "no free replay slot|laps already", "full" }, new[] { "gone already", "nothere" }, new[] { "missing from the save|no ghost in slot", "missing" }, new[] { "no save|No save", "nosave" } })
                if (Regex.IsMatch(t, p[0])) return p[1];
            return "error";
        }

        // For the pictures and the tests: answers out of a file, "script command" -> what it says.
        Answer Canned(string script, IList<string> args)
        {
            if (canned == null)
            {
                string f = Environment.GetEnvironmentVariable("GT5_LAUNCHER_ANSWERS");
                try { canned = string.IsNullOrEmpty(f) ? null : ModTools.Json(File.ReadAllText(f)); } catch { }
                if (canned == null) canned = new Dictionary<string, object>();
            }
            object o; string key = script + " " + (args.Count > 0 ? args[0] : ""); Asked.Add(script + " " + string.Join(" ", new List<string>(args).ToArray()));
            var r = canned.TryGetValue(key, out o) ? o as Dictionary<string, object> : null;
            if (r == null) return new Answer { Why = "look" };
            return new Answer { Ok = !r.ContainsKey("why"), Why = ModTools.Str(r, "why"), R = r };
        }
    }
}
