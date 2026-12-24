// The game's own version (1.00 on the disc, 2.xx with Sony's updates) and its packages: which one is there, changing it, and finishing
// or taking back a change that was cut short.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;

namespace Gt5Launcher
{
    class VersionWork
    {
        readonly Hub A;
        Paths P { get { return A.P; } }
        public VersionWork(Hub a) { A = a; }

        string now;
        // "01.00", "02.11", ...; "" when it can't be read. The update's PARAM.SFO in hdd0\\game, else the disc's.
        public string Now { get { if (now == null) now = Read(); return now; } }
        public void Forget() { now = null; }
        string Read()
        {
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_GAME");   // tests and pictures: as if this were the version
            if (!string.IsNullOrEmpty(test)) return test;
            string v = "";
            try
            {
                string id = Sfo(Path.Combine(P.Gt5, "vfs", "PS3_GAME", "PARAM.SFO"), "TITLE_ID");
                string g = Path.Combine(P.Gt5, "hdd0", "game", id == "" ? "-" : id);
                if (File.Exists(Path.Combine(g, "USRDIR", "EBOOT.BIN"))) v = Sfo(Path.Combine(g, "PARAM.SFO"), "APP_VER");
                if (v == "") v = Sfo(Path.Combine(P.Gt5, "vfs", "PS3_GAME", "PARAM.SFO"), "APP_VER");
            }
            catch { }
            return v;
        }
        // A string of a PARAM.SFO, "" when it can't be read.
        public static string Sfo(string file, string key)
        {
            try
            {
                if (!File.Exists(file)) return "";
                byte[] d = File.ReadAllBytes(file);
                if (d.Length < 20 || BitConverter.ToUInt32(d, 0) != 0x46535000) return "";
                int keys = BitConverter.ToInt32(d, 8), data = BitConverter.ToInt32(d, 12), n = BitConverter.ToInt32(d, 16);
                for (int i = 0; i < n && 20 + i * 16 + 16 <= d.Length; i++)
                {
                    int e = 20 + i * 16, k = keys + BitConverter.ToUInt16(d, e), end = k;
                    while (end < d.Length && d[end] != 0) end++;
                    if (Encoding.ASCII.GetString(d, k, end - k) != key) continue;
                    int len = BitConverter.ToInt32(d, e + 4), at = data + BitConverter.ToInt32(d, e + 12);
                    return at < 0 || len < 0 || at + len > d.Length ? "" : Encoding.UTF8.GetString(d, at, len).TrimEnd('\0');
                }
            }
            catch { }
            return "";
        }

        string Change { get { return A.Script("version_change.ps1"); } }
        string Setup { get { string s = P.Root == null ? "" : Path.Combine(P.Root, "setup.ps1"); return File.Exists(s) ? s : null; } }

        // What game_version.ps1 -Show says about it, asked beside the window.
        public void Show(Action<GameVersions> then)
        {
            string file = A.Script("game_version.ps1"), gt5 = P.Gt5;
            var th = new System.Threading.Thread(delegate ()
            {
                string all = "";
                try
                {
                    var psi = new ProcessStartInfo("powershell.exe", "-NoProfile -NonInteractive -ExecutionPolicy Bypass -File " + HelperProcess.Quote(file) + " -Show -Gt5 " + HelperProcess.Quote(gt5))
                    { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, StandardOutputEncoding = Encoding.UTF8 };
                    using (var p = Process.Start(psi)) { all = p.StandardOutput.ReadToEnd(); p.WaitForExit(20000); }
                }
                catch { }
                var g = GameVersions.Read(all);
                A.Later(delegate { then(g); });
            });
            th.IsBackground = true; th.Start();
        }

        // Sony's packages (updates, DLC), by the port's own unpacker (install_pkg.ps1).
        public void Packages(string[] files)
        {
            if (!A.Free() || Unfinished("cut")) return;
            Go(new HelperJob { TitleKey = "j.pkg", Script = A.Script("install_pkg.ps1"), Log = "install_pkg" }, files, delegate (string l)
            {
                if (l.StartsWith("A game mod is installed")) return "ver.modon";
                if (l.StartsWith("The save couldn't be backed up first")) return "save.nobackup";
                if (l.Contains("This install is missing a part")) return "fail.update";
                if (l.StartsWith("Updates install only in order")) return "pkg.order";
                if (l.Contains("None of those is a PS3 package") || l.Contains("No .pkg files")) return "pkg.notpkg";
                if (l.StartsWith("Not installed:")) return "pkg.some";
                return null;
            }, null);
        }
        // To another version: downloads Sony's updates or puts the disc's version back (game_version.ps1), then builds the game for it.
        // then: instead of the build, with (it worked, the game still needs building).
        public void To(string ver, Action<bool, bool> then)
        {
            if (!A.Free() || Unfinished("cut")) return;
            Go(new HelperJob { TitleKey = "j.version", Script = A.Script("game_version.ps1"), Log = "game_version" }, new[] { "-To", ver }, delegate (string l)
            {
                if (l.StartsWith("A game mod is installed")) return "ver.modon";
                if (l.StartsWith("The save couldn't be backed up first")) return "save.nobackup";
                if (l.StartsWith("Not enough free space")) return "fail.space";
                if (l.StartsWith("Downloading update") || l.Contains("didn't come down as Sony lists it")) return "ver.net";
                if (l.Contains("This install is missing a part")) return "fail.update";
                if (l.StartsWith("The game isn't at") || l.StartsWith("The update's executable")) return "ver.notdone";
                return null;
            }, then);
        }
        void Go(HelperJob j, string[] args, Func<string, string> why, Action<bool, bool> then)
        {
            j.Args.AddRange(args);
            j.Env["GT5_PKG_NOPAUSE"] = "1";
            string from = ""; bool rebuild = false, build = false;
            j.Explain = delegate (string l, bool worked)
            {
                // A game update brings a new executable: the game is converted and built for it right after.
                if (worked)
                {
                    if (l.StartsWith("Next: run setup")) { build = Setup != null; return build ? null : "fail.update"; }
                    return l.StartsWith("DLC: the vouchers") ? "pkg.dlc" : null;
                }
                string told = VersionChange.Told(l, "notin", ref from, ref rebuild);
                return why(l) ?? told;
            };
            j.Ended = delegate (bool ok)
            {
                Forget();
                if (!ok && NotDone(from, rebuild)) return;
                if (then != null) { then(ok, ok && build); return; }
                if (ok && build) Build(null);
            };
            A.Run(j);
        }
        // setup.ps1 does whatever is still to do: for a new game executable, convert it and build the game.
        public void Build(Action<bool> then)
        {
            if (Setup == null) return;
            var j = new HelperJob { TitleKey = "j.build", Script = Setup, Log = "setup" };
            string from = ""; bool rebuild = false;
            // setup.ps1 puts the version before back itself when it can't build this one.
            j.Explain = delegate (string l, bool worked) { return worked ? null : VersionChange.Told(l, "failed", ref from, ref rebuild); };
            j.Ended = delegate (bool ok) { Forget(); if (!ok) NotDone(from, rebuild); if (then != null) then(ok); };
            A.Run(j);
        }
        // A change of version, or its build, didn't get to its end. from: the version its script has put back ("" when the script was
        // stopped, by Cancel say: then that is done here). false: nothing was kept to go back to.
        bool NotDone(string from, bool rebuild)
        {
            if (from == "") { if (!VersionChange.Pending(P)) return false; Back("-Back", "stopped"); return true; }
            if (rebuild) Build(null);
            return true;
        }
        // version_change.ps1 puts the version before back (-Back), or does what is right for a change that was cut short (-Settle). It
        // renames what was kept, so it takes moments; it has no Cancel.
        void Back(string what, string how)
        {
            if (!File.Exists(Change)) { A.Say(T.Get("fail.other")); return; }
            var j = new HelperJob { TitleKey = "j.version", StartKey = "st.working", Script = Change, Log = "version_change", NoCancel = true };
            j.Args.AddRange(new[] { what, "-Gt5", P.Gt5 });
            string from = ""; bool rebuild = false;
            j.Explain = delegate (string l, bool worked)
            {
                if (worked) { VersionChange.Told(l, how, ref from, ref rebuild); return null; }
                return l.Contains("in another window") ? "vc.busy" : l.Contains("in use") ? "fail.game" : null;
            };
            j.Ended = delegate (bool ok) { Forget(); if (ok && rebuild) Build(null); };
            A.Run(j);
        }
        // The change is done and the PC went off while what was kept was being deleted: the rest goes now.
        public void LeftOver()
        {
            var v = VersionChange.Read(P);
            if (v == null || v.Stage != "done" || v.Busy || !File.Exists(Change)) return;
            try
            {
                Process.Start(new ProcessStartInfo("powershell.exe", "-NoProfile -NonInteractive -ExecutionPolicy Bypass -File " + HelperProcess.Quote(Change) +
                                                   " -Settle -Gt5 " + HelperProcess.Quote(P.Gt5)) { UseShellExecute = false, CreateNoWindow = true, WindowStyle = ProcessWindowStyle.Hidden });
            }
            catch { }
        }
        // At start, and before anything that needs the game whole: a change of version that isn't done. One cut short while its files were
        // put in place goes back by itself; where only the build is left the player chooses. false: there is none.
        public bool Unfinished(string how)
        {
            var v = VersionChange.Read(P);
            if (v == null || v.Stage == "done") return false;
            if (A.Look) return false;
            if (A.Busy || A.Game.Up) { A.Say(T.Get("e.busy")); return true; }
            if (v.Busy) { A.Say(T.Get("vc.busy")); return true; }
            if (v.Stage != "build") { Back("-Settle", how); return true; }
            if (A.Shell == null) return true;
            string to = v.To == "" ? "2.xx" : v.To, from = v.From == "" ? "1.00" : v.From;
            A.Shell.Ask(string.Format(T.Get("vc.to"), to), null, T.Get("b.finish"), string.Format(T.Get("h.back"), from), delegate { Build(null); }, delegate { if (A.Free()) Back("-Back", "stopped"); });
            return true;
        }
    }
}
