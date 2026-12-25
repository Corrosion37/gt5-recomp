// How a run ended, and the report about it.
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
    // ---- Problem reports: after a crash or a freeze ----------------------------------------------------
    // How a run ended, from its exit code and GT5\logs\play.err (one file a run: play.bat keeps the one before as
    // play.prev.err): a crash ([CRASH] / [ABORT] lines, or an exit code that isn't one of the game's own after it had
    // shown pictures), a freeze (a [HANG] report the game didn't recover from) or a start that never showed a picture.
    // Graphics: the renderer stopped for good (a graphics driver reset, a card that hung or went away): exit code 21,
    // or the game's own report file says "graphics stopped".
    enum RunEnd { Fine, Crash, Freeze, NoStart, Graphics }

    class RunVerdict
    {
        public RunEnd Kind = RunEnd.Fine;
        public string Key = "";          // which run (ProblemReport.RunKey)
        public bool Picture;             // it showed at least one picture
        public bool Quit;                // its log says it was asked to end ("[quit]": the player, or Windows)
        public int? Code;                // its exit code, when known
        public double Seconds = -1;      // how long it ran, when known
        public string Windows = "";      // what Windows recorded about its end (the launcher's own line in play.err)
        public string Disc = "";         // the game's title ID (BCES00569, BCUS98114, ...)
        public bool Used;                // the player saved a report or opened the report page
        public int Cpu;                  // the game's start-up check refused this processor: 1 build again here, 2 too old
        public readonly List<string> Lines = new List<string>();   // the log lines that say what happened
        // The game's own report files of this run (GameReport), newest first, at most 3: the ones that say the game
        // went on afterwards too (they go in the ZIP but say nothing about how the run ended).
        public readonly List<GameReport> Reports = new List<GameReport>();
        public bool Note;                // one of them says how the run ended: the line has the one button (MakeReport)
        public DateTime Since;           // a line shown while the game runs: when the run started (its report files are
                                         // looked up when the report is made); else DateTime.MinValue
        public string Zip;               // the report made for it (file name only), once made
        public readonly StartTrouble.Seen Start = new StartTrouble.Seen();   // what its log said about why it stopped
    }

    // One report file the game wrote itself (the freeze job, 10 Dec 2026): logs\freeze_<yyyymmdd-hhmmss>.txt or
    // logs\crash_<...>.txt beside play.err. Its first line is "GT5 Recomp problem report 1", then "key: value" lines
    // (kind, summary, when, uptime, release, game, renderer, gpu, cpu, os, memory, screen, where), then sections that
    // each start "== ". A section "== after" means the game went on afterwards: a long stall, not how the run ended.
    class GameReport
    {
        public string FullPath;          // its full path (never logged, never in a link)
        public string Name;              // its file name
        public DateTime Made;            // from its name (else its time)
        public bool After;               // the game went on afterwards
        public readonly Dictionary<string, string> Head = new Dictionary<string, string>();
        public string Get(string key) { string s; return Head.TryGetValue(key, out s) ? s : ""; }
        // kind crash: a crash; graphics stopped: the graphics; any other (game stopped, stopped before the first
        // picture, picture stopped, test: <name>): a freeze. A file cut short before its kind: by its name.
        public RunEnd Verdict
        {
            get
            {
                string k = Get("kind").ToLowerInvariant();
                if (k == "") return Name.StartsWith("crash_", StringComparison.OrdinalIgnoreCase) ? RunEnd.Crash : RunEnd.Freeze;
                return k == "crash" ? RunEnd.Crash : k == "graphics stopped" ? RunEnd.Graphics : RunEnd.Freeze;
            }
        }
    }

    // play.err read as it grows while the game runs: +1 when a freeze report starts, -1 when the game draws again within
    // ProblemReport.LongFreeze s (a longer freeze keeps its line: it counts at the end too).
    class HangWatch
    {
        readonly string path;
        long at;
        string part = "";
        bool open, first;
        public HangWatch(string path) { this.path = path; }
        public int Poll()
        {
            bool was = open, longOne = false;
            try
            {
                using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
                {
                    long len = f.Length;
                    if (len < at) { at = 0; part = ""; }                               // a new run started the file again
                    if (len - at > (8L << 20)) { at = len - (8L << 20); part = ""; }   // only the newest 8 MB
                    if (len > at)
                    {
                        f.Seek(at, SeekOrigin.Begin);
                        var b = new byte[len - at];
                        int n = 0, r;
                        while (n < b.Length && (r = f.Read(b, n, b.Length - n)) > 0) n += r;
                        at += n;
                        string text = part + Encoding.UTF8.GetString(b, 0, n);
                        int last = text.LastIndexOf('\n');
                        part = last < 0 ? text : text.Substring(last + 1);
                        if (part.Length > 65536) part = "";
                        if (last >= 0)
                            foreach (var l in text.Substring(0, last).Split('\n'))
                            {
                                // No picture 90 s after the start and nothing moving (the game's report "stopped
                                // before the first picture"): the line too, until a first picture comes after all.
                                if (StartTrouble.FirstStall(l)) { open = true; first = true; continue; }
                                if (first && open && ProblemReport.PictureLine.IsMatch(l)) { open = false; first = false; continue; }
                                if (!l.StartsWith("[HANG]", StringComparison.Ordinal)) continue;
                                if (ProblemReport.HangLine.IsMatch(l)) open = true;
                                else if (open && l.StartsWith("[HANG] flips again", StringComparison.Ordinal))
                                {
                                    open = false;
                                    if (ProblemReport.AgainSeconds(l) >= ProblemReport.LongFreeze) longOne = true;
                                }
                            }
                    }
                }
            }
            catch { }
            if (longOne && !open) return was ? 0 : 1;   // a long one (begun and ended between two looks, maybe): its line stays
            if (open == was) return 0;
            return open ? 1 : -1;
        }
    }

    // Why a start went wrong, in plain words, when the run's log or this PC says so for sure (the install job, 17 Dec
    // 2026: black screens and starts that end at once were the commonest first-start reports, and the line only said
    // "didn't start"). The sentence replaces the report line's own for a run that showed no picture or crashed; the
    // buttons stay. No sure sign, no sentence: nothing is guessed. Each one found goes to launcher.log once.
    static class StartTrouble
    {
        // What one run's log said, line by line (ProblemReport.Classify).
        internal class Seen
        {
            public bool D3d, Window;              // "[rsx] live-draw init FAILED: Direct3D 12 ...", "[rsx] backend init FAILED"
            public string Card = "";              // "[gpu] <name>, N MB of its own memory": DirectX 12 had a card
            public string CrashIn = "";           // "[CRASH] module=<address> <file> rva=...": the file it crashed in
            public string Said;                   // the key last written to launcher.log
        }
        static readonly Regex CardLine = new Regex(@"^\[gpu\] (.+?), \d+ MB of its own memory", RegexOptions.CultureInvariant);
        static readonly Regex CrashLine = new Regex(@"^\[CRASH\] module=\S+ (\S+) rva=", RegexOptions.CultureInvariant);
        static readonly Regex WindowsIn = new Regex(@"crashed with exception 0x\S+ in (\S+?) at offset", RegexOptions.CultureInvariant);
        // Overlays other programs put into every game (a frequent cause of crashes in other ports too): file, program.
        static readonly string[,] Overlays = {
            { "rtsshooks64.dll", "RivaTuner (RTSS)" }, { "graphics-hook64.dll", "OBS Studio" },
            { "discordhook64.dll", "Discord" }, { "gameoverlayrenderer64.dll", "Steam" },
            { "eosovh-win64-shipping.dll", "Epic Games Launcher" }, { "igo64.dll", "EA app" },
            { "nahimicosd.dll", "Nahimic" }, { "nahimicmsiosd.dll", "Nahimic" }, { "reshade64.dll", "ReShade" },
            { "specialk64.dll", "Special K" }, { "nvspcap64.dll", "NVIDIA app" } };
        // The Microsoft C++ runtime files gt5.exe loads (it is built against them; Windows has them when any program
        // installed Microsoft's Visual C++ Redistributable, else nothing starts at all: code 0xC0000135).
        static readonly string[] Runtime = { "vcruntime140.dll", "vcruntime140_1.dll", "msvcp140.dll" };
        const int DllNotFound = unchecked((int)0xC0000135);

        internal static void Look(Seen s, string l)
        {
            if (l.StartsWith("[rsx] live-draw init FAILED: Direct3D 12", StringComparison.Ordinal)) s.D3d = true;
            else if (l.StartsWith("[rsx] backend init FAILED", StringComparison.Ordinal)) s.Window = true;
            else if (s.Card == "" && l.StartsWith("[gpu] ", StringComparison.Ordinal)) { var m = CardLine.Match(l); if (m.Success) s.Card = m.Groups[1].Value.Trim(); }
            else if (s.CrashIn == "" && l.StartsWith("[CRASH] module=", StringComparison.Ordinal)) { var m = CrashLine.Match(l); if (m.Success) s.CrashIn = m.Groups[1].Value; }
        }

        // The game's report "stopped before the first picture" in play.err (runtime freeze_report.inc).
        internal static bool FirstStall(string l)
        {
            return l.StartsWith("[freeze] report written", StringComparison.Ordinal) && l.IndexOf("(stopped before the first picture)", StringComparison.Ordinal) >= 0;
        }

        // The runtime files neither Windows nor gt5.exe's folder has ("" when all are there).
        internal static string MissingRuntime(Paths p)
        {
            var miss = new List<string>();
            try
            {
                // A 32-bit launcher sees SysWOW64 as System32: Sysnative is the 64-bit one gt5.exe uses.
                string sys = Environment.Is64BitProcess || !Environment.Is64BitOperatingSystem ? Environment.SystemDirectory
                           : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "Sysnative");
                string exeDir = Path.GetDirectoryName(p.Exe);
                foreach (var f in Runtime)
                    if (!File.Exists(Path.Combine(sys, f)) && !File.Exists(Path.Combine(exeDir, f))) miss.Add(f.ToUpperInvariant().Replace(".DLL", ".dll"));
            }
            catch { return ""; }
            return string.Join(", ", miss.ToArray());
        }

        // A string value of a PARAM.SFO ("" when it can't be read).
        internal static string SfoValue(string path, string key)
        {
            try
            {
                byte[] b = File.ReadAllBytes(path);
                if (b.Length < 20 || b[1] != (byte)'P' || b[2] != (byte)'S' || b[3] != (byte)'F') return "";
                int keyT = BitConverter.ToInt32(b, 8), dataT = BitConverter.ToInt32(b, 12), n = BitConverter.ToInt32(b, 16);
                for (int i = 0; i < n && 20 + i * 16 + 16 <= b.Length; i++)
                {
                    int e = 20 + i * 16, ko = BitConverter.ToUInt16(b, e), fmt = BitConverter.ToUInt16(b, e + 2);
                    int len = BitConverter.ToInt32(b, e + 4), off = BitConverter.ToInt32(b, e + 12);
                    int k0 = keyT + ko, k1 = k0;
                    while (k1 < b.Length && b[k1] != 0) k1++;
                    if (fmt == 0x0404 || Encoding.ASCII.GetString(b, k0, k1 - k0) != key || dataT + off + len > b.Length) continue;
                    return Encoding.UTF8.GetString(b, dataT + off, len).TrimEnd('\0').Trim();
                }
            }
            catch { }
            return "";
        }

        // A game whose installed mod (USRDIR\mod_installed.txt) was made for another game update than the one it is at
        // now: { the game's update, the mod's }, else null. The mod's update is its list's "game:" line (install_mod.ps1
        // writes it since #170), else the one in its name (GT5_2.11_Master_Mod_...). Unknown on either side: null.
        internal static string[] ModOtherVersion(Paths p)
        {
            try
            {
                string games = Path.Combine(p.Gt5, "hdd0", "game");
                if (!Directory.Exists(games)) return null;
                foreach (string g in Directory.GetDirectories(games))
                {
                    string f = Path.Combine(g, "USRDIR", "mod_installed.txt");
                    if (!File.Exists(f)) continue;
                    string need = "", mod = "";
                    foreach (string l in File.ReadAllLines(f))
                    {
                        if (need == "" && l.StartsWith("game: ", StringComparison.Ordinal)) need = l.Substring(6).Trim();
                        else if (mod == "" && l.StartsWith("mod: ", StringComparison.Ordinal)) mod = l.Substring(5).Trim();
                    }
                    if (need == "") { var m = ModNameVer.Match(mod); if (m.Success) need = m.Groups[1].Value; }
                    string have = SfoValue(Path.Combine(g, "PARAM.SFO"), "APP_VER").TrimStart('0');
                    if (need != "" && have != "" && have != need) return new[] { have, need };
                }
            }
            catch { }
            return null;
        }
        static readonly Regex ModNameVer = new Regex(@"^GT5_(\d\.\d\d)_", RegexOptions.CultureInvariant);

        static string OverlayOf(string file)
        {
            string f = Path.GetFileName(file ?? "").ToLowerInvariant();
            for (int i = 0; i < Overlays.GetLength(0); i++) if (f == Overlays[i, 0]) return Overlays[i, 1];
            return null;
        }

        // The key and its {0} for a run, or null. vulkan: the Vulkan renderer is the one chosen; gpu: this PC's cards.
        internal static string[] Why(Paths p, RunVerdict v, bool vulkan, GpuInfo gpu)
        {
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_START_TEST");   // screenshots: one sentence
            if (!string.IsNullOrEmpty(test)) return new[] { "start." + test, test == "overlay" ? "RivaTuner (RTSS)" : test == "vcrt" ? "VCRUNTIME140_1.dll" : "" };
            if (v == null || v.Kind == RunEnd.Fine || v.Kind == RunEnd.Graphics || (v.Kind == RunEnd.Freeze && v.Picture)) return null;
            var s = v.Start;
            bool noStart = v.Kind == RunEnd.NoStart || (v.Kind == RunEnd.Freeze && !v.Picture);
            // Nothing started: the runtime files, else Windows' own "a file the game needs is missing".
            string miss = noStart ? MissingRuntime(p) : "";
            if (miss != "") return new[] { "start.vcrt", miss.Split(',')[0] };
            if (v.Code == DllNotFound) return new[] { "start.dll", "" };
            // The graphics: no driver at all (Windows lists only its own stand-in), DirectX 12, the window.
            if (noStart && (s.D3d || s.Window || v.Code == 20))
            {
                bool driver = false;
                if (gpu != null) foreach (var n in gpu.Names) if (n.IndexOf("Microsoft Basic", StringComparison.OrdinalIgnoreCase) < 0) driver = true;
                if (gpu != null && gpu.Names.Count > 0 && !driver) return new[] { "start.nodriver", "" };
                // (the card that answered, when one did, goes to launcher.log only)
                if (s.D3d || v.Code == 20) return new[] { "start.d3d12", s.Card };
                return new[] { vulkan ? "start.vulkan" : "start.window", "" };
            }
            // A game update went over the installed mod: the game runs the mod's scripts for its own update with a newer
            // executable and closes soon after it starts (#170: 2.17 under the Master Mod's 2.11 files, 20 s every time).
            string[] mv = ModOtherVersion(p);
            if (mv != null) return new[] { "start.modver", mv[0] };
            // Another program's overlay was where it crashed.
            string o = OverlayOf(s.CrashIn);
            if (o == null) { var m = WindowsIn.Match(v.Windows ?? ""); if (m.Success) o = OverlayOf(m.Groups[1].Value); }
            if (o != null) return new[] { "start.overlay", o };
            if ((v.Windows ?? "").IndexOf("Microsoft Defender acted on", StringComparison.Ordinal) >= 0) return new[] { "start.defender", "" };
            // The player closed the black window before the first picture (exit 0, a [quit] line, no note of a stall).
            if (v.Kind == RunEnd.NoStart && v.Quit && !v.Picture && !v.Note && v.Code == 0) return new[] { "start.early", "" };
            return null;
        }

        // The report line's sentence, or null (the line keeps its own).
        internal static string Line(Paths p, RunVerdict v, bool vulkan, GpuInfo gpu, out string key)
        {
            string[] w = null; key = "";
            try { w = Why(p, v, vulkan, gpu); } catch { }
            if (w == null) return null;
            key = w[0];
            if (v != null && v.Start.Said != w[0])
            {
                v.Start.Said = w[0];
                try { ProblemReport.Log(p, "start: likely reason " + w[0] + (w[1] != "" ? " (" + w[1] + ")" : "")); } catch { }
            }
            string t = T.Get(w[0]);
            return t.IndexOf("{0}", StringComparison.Ordinal) >= 0 ? string.Format(t, w[1]) : t;
        }
    }

    // The report the player saves (one ZIP of a few MB at most) and the page they open. Nothing is ever sent by the
    // launcher. Everything in the ZIP passes through Scrubber first: no Windows user name, no PC name and no folder
    // outside the game's own.
    static class ProblemReport
    {
        const string Repo = "https://github.com/MormonFTP-hub/gt5-recomp";
        static readonly Encoding Utf8Strict = new UTF8Encoding(false, true);
        // A picture reached the screen: the renderers' first-frame lines, their 5-second counts, or a freeze report
        // (one comes only after pictures).
        internal static readonly Regex PictureLine = new Regex(@"^\[(live-draw\] (frame|flip) \d|present\] [1-9]|pacing\] |frame-time\] |stutter\] 5 s to t=\d+ s: [1-9]|framegen\] version|menu\] (settings|in-game) menu ready|HANG\] the game has asked|RSX vulkan\] (engine: async shaders|engine: depth read|\[slow-frame\]))", RegexOptions.CultureInvariant);
        internal static readonly Regex HangLine = new Regex(@"^\[HANG\] .*\bno (flip|picture) for\b", RegexOptions.CultureInvariant);
        static readonly Regex AgainLine = new Regex(@"^\[HANG\] flips again .*\bafter (\d+) s\b", RegexOptions.CultureInvariant);
        // A freeze the game came back from still counts when the picture stood still this long (the game's report
        // comes after 8 s).
        internal const int LongFreeze = 10;
        // "[HANG] flips again (flip 1826) after 18 s without one": 18 (0 when the line doesn't say).
        internal static int AgainSeconds(string l)
        {
            var m = AgainLine.Match(l);
            int s;
            return m.Success && int.TryParse(m.Groups[1].Value, NumberStyles.Integer, CultureInfo.InvariantCulture, out s) ? s : 0;
        }
        static readonly Regex EndLine = new Regex(@"^\[launcher\] the game ended with exit code (-?\d+)(?:; Windows says: (.*))?", RegexOptions.CultureInvariant);
        static readonly Regex DiscId = new Regex(@"\b(BC[AEJKU]S\d{5}|BL[AEJKU]S\d{5})\b", RegexOptions.CultureInvariant);
        // Lines worth keeping from the middle of a long log: the PC's parts and the settings in use; also the few,
        // capped picture-fault lines (#157): [pick] (LD_PICK, F2), [tex-empty], [tex-surf], [cube-src], [one-off].
        static readonly Regex KeyLine = new Regex(@"^\[(gpu|settings|launcher|exit-chain|mods|spu-native|res-scale|upscale|fsr|xess|shaders|cellVideoOut|threads\] every|win\] |menu\] settings menu|framegen\] (NVIDIA|AMD|version)|cellAudio\] sound|wheel\] (found|no)|RSX vulkan\] (using|device)|present\] vertical|freeze\] report written|pick\]|tex-empty\]|tex-surf\]|cube-src\]|one-off\])", RegexOptions.CultureInvariant);
        static readonly Regex Secret = new Regex(@"^(\s*set\s+""?)([A-Z0-9_]*(TOKEN|PASSWORD|PASSWD|SECRET|API_?KEY|AUTH)[A-Z0-9_]*)=([^""\r\n]*)", RegexOptions.Multiline | RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);
        // The game's own report files (GameReport): their names, and its line in play.err when it wrote one
        // ("[freeze] report written: logs\freeze_20261210-140533.txt (game stopped)").
        static readonly Regex ReportName = new Regex(@"^(?:freeze|crash)_(\d{8}-\d{6})(?:[-_]\d+)?\.txt$", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);
        static readonly Regex ReportLine = new Regex(@"^\[freeze\] report written: .*?\b((?:freeze|crash)_\d{8}-\d{6}(?:[-_]\d+)?\.txt)", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);
        // A path in a report's header value (what the scrubber left of one, too): left out of the report page's text.
        static readonly Regex InternetIp = new Regex(@"(?<![\d.])(?!(?:0|10|127|255)\.|192\.168\.|169\.254\.|172\.(?:1[6-9]|2\d|3[01])\.)\d{1,3}\.\d{1,3}\.\d{1,3}\.\d{1,3}(?![\d.])", RegexOptions.CultureInvariant);
        static readonly Regex PathWord = new Regex(@"\S*(?:\\|[A-Za-z]:/|%[A-Za-z][A-Za-z0-9()]*%|<folder>)\S*", RegexOptions.CultureInvariant);

        // Which run: play.err's first 4 KB (its thread ids and times differ every run), and its time when shorter.
        public static string RunKey(string err)
        {
            try
            {
                byte[] b;
                using (var f = new FileStream(err, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) b = ReadBytes(f, 4096);
                string k;
                using (var sha = System.Security.Cryptography.SHA1.Create()) k = BitConverter.ToString(sha.ComputeHash(b), 0, 10).Replace("-", "");
                if (b.Length < 4096) k += "-" + File.GetLastWriteTimeUtc(err).Ticks.ToString(CultureInfo.InvariantCulture);
                return k;
            }
            catch { return ""; }
        }

        // How a run ended from its log and exit code alone (as before the game wrote report files of its own).
        public static RunVerdict Classify(string err, int? code, double seconds)
        {
            return Classify(null, err, code, seconds, DateTime.MaxValue);
        }

        // The last run (play.err), looked at later: at the launcher's start, or for a report saved from Help. Its report
        // files are the ones play.err names and the others of the last three days not dealt with yet (each new run marks
        // the ones before it as dealt with: MarkOldReports).
        public static RunVerdict LastRun(Paths p)
        {
            return Classify(p, Path.Combine(p.Logs, "play.err"), null, -1, DateTime.Now.AddDays(-3));
        }

        // p given: the game's own report files of the run count too (FindReports: the ones play.err names, and the
        // others written at or after since that weren't dealt with before). The newest that doesn't say the game went
        // on afterwards says how the run ended, unless its log is sure: [CRASH] / [ABORT] lines, or the graphics
        // stopped (exit code 21, or the renderer's "[win] the renderer stopped for good" line). A run with no report
        // file of its own is read from its log and exit code alone, as before.
        public static RunVerdict Classify(Paths p, string err, int? code, double seconds, DateTime since)
        {
            var v = new RunVerdict { Code = code, Seconds = seconds, Key = RunKey(err) };
            var lines = ReadLines(err);
            int crashAt = -1, hangAt = -1, longAt = -1, againAt = -1, gpuAt = -1, failAt = -1, sweepAt = -1;
            bool hangOpen = false;
            int? logged = null;
            var named = new List<string>();
            for (int i = 0; i < lines.Count; i++)
            {
                string l = lines[i];
                if (l.Length == 0 || l[0] != '[') continue;
                if (!v.Picture && PictureLine.IsMatch(l)) v.Picture = true;
                if (!v.Quit && l.StartsWith("[quit]", StringComparison.Ordinal)) v.Quit = true;
                if (crashAt < 0 && (l.StartsWith("[CRASH]", StringComparison.Ordinal) || l.StartsWith("[ABORT]", StringComparison.Ordinal))) crashAt = i;
                if (sweepAt < 0 && l.StartsWith("[sweep]", StringComparison.Ordinal)) sweepAt = i;   // the cause of what crashed after it
                if (gpuAt < 0 && l.StartsWith("[win] the renderer stopped for good", StringComparison.Ordinal)) gpuAt = i;
                if (failAt < 0 && (l.StartsWith("[d3d-fail]", StringComparison.Ordinal) || l.StartsWith("[dred]", StringComparison.Ordinal))) failAt = i;
                if (l.StartsWith("[freeze] ", StringComparison.Ordinal) && named.Count < 16)
                {
                    var rm = ReportLine.Match(l);
                    if (rm.Success) named.Add(rm.Groups[1].Value.ToLowerInvariant());
                }
                if (l.StartsWith("[HANG]", StringComparison.Ordinal))
                {
                    if (HangLine.IsMatch(l)) { if (!hangOpen) hangAt = i; hangOpen = true; }
                    else if (hangOpen && l.StartsWith("[HANG] flips again", StringComparison.Ordinal))
                    {
                        // It drew again: a freeze all the same when the picture stood still for LongFreeze s or more.
                        hangOpen = false;
                        if (AgainSeconds(l) >= LongFreeze && longAt < 0) { longAt = hangAt; againAt = i; }
                    }
                }
                if (l.StartsWith("[launcher]", StringComparison.Ordinal))
                {
                    var m = EndLine.Match(l);
                    int c;
                    if (m.Success && int.TryParse(m.Groups[1].Value, NumberStyles.Integer, CultureInfo.InvariantCulture, out c)) { logged = c; v.Windows = m.Groups[2].Value; }
                }
                if (v.Disc == "" && i < 5000) { var d = DiscId.Match(l); if (d.Success) v.Disc = d.Groups[1].Value; }
                if (v.Cpu == 0 && i < 20) v.Cpu = CpuLine(l);
                StartTrouble.Look(v.Start, l);
            }
            if (!v.Code.HasValue) v.Code = logged;
            if (crashAt >= 0)
            {
                v.Kind = RunEnd.Crash;
                if (sweepAt >= 0) v.Lines.Add(lines[sweepAt]);
                for (int i = crashAt; i < lines.Count && v.Lines.Count < 40; i++)
                    if (lines[i].StartsWith("[CRASH]", StringComparison.Ordinal) || lines[i].StartsWith("[ABORT]", StringComparison.Ordinal)) v.Lines.Add(lines[i]);
            }
            else if (v.Code == 21 || gpuAt >= 0)
            {
                // The graphics stopped (rsx_null_backend_fatal(2): a driver reset, a card that hung or went away; the
                // game said so in a message and ended with 21). Before: read as "the window was closed", i.e. fine. It
                // comes before a [HANG] report: the picture stands still while that message waits for its OK.
                v.Kind = RunEnd.Graphics;
                int startAt = failAt >= 0 ? failAt : gpuAt >= 0 ? gpuAt : lines.Count;
                for (int i = startAt; i < lines.Count && v.Lines.Count < 24; i++)
                {
                    string l = lines[i];
                    if (l.StartsWith("[d3d-fail]", StringComparison.Ordinal) || l.StartsWith("[dred]", StringComparison.Ordinal) ||
                        l.StartsWith("[win] the renderer stopped", StringComparison.Ordinal)) v.Lines.Add(l);
                }
            }
            else if (hangOpen || longAt >= 0)
            {
                v.Kind = RunEnd.Freeze;
                // The report's first line, where the busiest threads were, and when it drew again.
                int at = hangOpen ? hangAt : longAt;
                for (int i = at; i < lines.Count && i < at + 400 && v.Lines.Count < 24; i++)
                {
                    string l = lines[i];
                    if (i == at || l.StartsWith("[HANG] host thread", StringComparison.Ordinal) || l.StartsWith("[HANG]     ", StringComparison.Ordinal)) v.Lines.Add(l);
                }
                if (!hangOpen) v.Lines.Add(lines[againAt]);
            }
            else if (v.Code.HasValue)
            {
                // The game's own ends: 0 (quit), 20 (its graphics couldn't start: it said so itself), 22 (built for
                // another processor: it said so itself, and Update is the fix, not a report); 21 is above. Any other
                // code is a crash once it had shown pictures, else a start that failed. 0 after a picture with no [quit]
                // line in the log is no quit: something ended the game (#143, #183), and its log's last line, "[exit]",
                // says what. Of about 1,900 runs in ten players' launcher logs only one PC's 5 were like that.
                int c = v.Code.Value;
                if (c == 20) v.Kind = RunEnd.NoStart;
                else if (c == 22 || c == 23) v.Kind = RunEnd.Fine;      // (23: an old game stays, this one never began)
                else if (c == 0) v.Kind = !v.Picture ? RunEnd.NoStart : v.Quit ? RunEnd.Fine : RunEnd.Crash;
                else v.Kind = v.Picture ? RunEnd.Crash : RunEnd.NoStart;
            }
            // The game's own report files of this run: the newest that doesn't say the game went on afterwards decides,
            // unless the log is sure (above). Those that say it went on go in the ZIP only.
            if (p != null)
            {
                v.Reports.AddRange(FindReports(p, since, named, true));
                foreach (var r in v.Reports)
                {
                    if (r.After) continue;
                    v.Note = true;
                    if (crashAt < 0 && v.Kind != RunEnd.Graphics) v.Kind = r.Verdict;
                    break;
                }
            }
            if (v.Kind != RunEnd.Fine && v.Lines.Count == 0)
                for (int i = Math.Max(0, lines.Count - 12); i < lines.Count; i++) if (lines[i].Trim() != "") v.Lines.Add(lines[i]);
            for (int i = 0; i < v.Lines.Count; i++) if (v.Lines[i].Length > 400) v.Lines[i] = v.Lines[i].Substring(0, 400) + " [...]";
            return v;
        }

        // src/gt5_cpuguard.c's line when it stopped the game at its start: "[cpu] built for avx2; this processor lacks
        // AVX2 ... (it has ...): the game has to be built again on this PC (Update in the launcher)" = 1, the same ending
        // "it is too old for the game" = 2; any other line 0.
        internal static int CpuLine(string l)
        {
            if (!l.StartsWith("[cpu] built for ", StringComparison.Ordinal) || l.IndexOf("; this processor lacks ", StringComparison.Ordinal) < 0) return 0;
            return l.IndexOf("too old for the game", StringComparison.Ordinal) >= 0 ? 2 : 1;
        }
        // That line in play.err's first lines, and gt5.exe not built since: what CpuLine says, else 0. (update.ps1's
        // Test-OtherCpuBuild asks the same, so Update now builds the game again even on the same version.)
        public static int CpuRefused(Paths p)
        {
            try
            {
                string err = Path.Combine(p.Logs, "play.err");
                if (!File.Exists(err) || !File.Exists(p.Exe) || File.GetLastWriteTimeUtc(err) <= File.GetLastWriteTimeUtc(p.Exe)) return 0;
                using (var r = new StreamReader(new FileStream(err, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)))
                    for (int i = 0; i < 20; i++)
                    {
                        string l = r.ReadLine();
                        if (l == null) break;
                        int c = CpuLine(l);
                        if (c != 0) return c;
                    }
            }
            catch { }
            return 0;
        }

        public static string KindText(RunVerdict v)
        {
            return v.Kind == RunEnd.Crash ? "crash" : v.Kind == RunEnd.Freeze ? "freeze" : v.Kind == RunEnd.NoStart ? "didn't start" :
                   v.Kind == RunEnd.Graphics ? "graphics stopped" : "fine";
        }

        // ---- the game's own report files (GameReport) ----
        static string ReportKey(string name) { return "report:" + name.ToLowerInvariant(); }

        // The report files in GT5\logs of one run: those named (by file name, from play.err's "[freeze] report written:"
        // lines) and those written at or after since; with skipSeen the ones already dealt with (MarkSeen) are left out,
        // a named one excepted. Newest first (by the time in the name), at most 3.
        public static List<GameReport> FindReports(Paths p, DateTime since, ICollection<string> named, bool skipSeen)
        {
            var found = new List<KeyValuePair<DateTime, FileInfo>>();
            try
            {
                var dir = new DirectoryInfo(p.Logs);
                if (dir.Exists)
                {
                    HashSet<string> seen = skipSeen ? SeenKeys(p) : null;
                    foreach (var f in dir.GetFiles("*.txt"))
                    {
                        var m = ReportName.Match(f.Name);
                        if (!m.Success) continue;
                        bool mine = named != null && named.Contains(f.Name.ToLowerInvariant());
                        if (!mine && (f.LastWriteTime < since || (seen != null && seen.Contains(ReportKey(f.Name))))) continue;
                        DateTime made;
                        if (!DateTime.TryParseExact(m.Groups[1].Value, "yyyyMMdd-HHmmss", CultureInfo.InvariantCulture, DateTimeStyles.None, out made)) made = f.LastWriteTime;
                        found.Add(new KeyValuePair<DateTime, FileInfo>(made, f));
                    }
                }
            }
            catch { }
            found.Sort(delegate (KeyValuePair<DateTime, FileInfo> a, KeyValuePair<DateTime, FileInfo> b)
            {
                int c = b.Key.CompareTo(a.Key);
                return c != 0 ? c : b.Value.LastWriteTimeUtc.CompareTo(a.Value.LastWriteTimeUtc);
            });
            var r = new List<GameReport>();
            for (int i = 0; i < found.Count && r.Count < 3; i++) r.Add(ReadReport(found[i].Value, found[i].Key));
            return r;
        }

        // Its header ("key: value" lines after the first, to the first "== " section) and whether it has an "== after"
        // section. One that can't be read (still being written, say) keeps only its name: it still goes in the ZIP.
        static GameReport ReadReport(FileInfo f, DateTime made)
        {
            var r = new GameReport { FullPath = f.FullName, Name = f.Name, Made = made };
            List<string> lines;
            try { lines = ReadLines(f.FullName); } catch { return r; }
            bool head = lines.Count > 0 && lines[0].StartsWith("GT5 Recomp problem report", StringComparison.Ordinal);
            for (int i = 1; i < lines.Count; i++)
            {
                string l = lines[i];
                if (l.StartsWith("== ", StringComparison.Ordinal))
                {
                    head = false;
                    if (l.StartsWith("== after", StringComparison.Ordinal)) r.After = true;
                    continue;
                }
                if (!head) continue;
                int c = l.IndexOf(':');
                if (c <= 0 || c > 24) continue;
                string k = l.Substring(0, c).Trim().ToLowerInvariant();
                if (k != "" && !r.Head.ContainsKey(k)) r.Head[k] = l.Substring(c + 1).Trim();
            }
            return r;
        }

        // A verdict's report files: the ones it was given (Classify), else for a line shown while the game ran, the ones
        // written since that run started.
        public static List<GameReport> RunReports(Paths p, RunVerdict v)
        {
            if (v.Reports.Count > 0 || v.Since == DateTime.MinValue) return v.Reports;
            return FindReports(p, v.Since, null, false);
        }

        // A new run starts: the report files already there belong to runs before it (dealt with: MarkSeen).
        public static void MarkOldReports(Paths p, DateTime before)
        {
            var keys = new List<string>();
            try
            {
                var dir = new DirectoryInfo(p.Logs);
                if (dir.Exists)
                    foreach (var f in dir.GetFiles("*.txt"))
                        if (ReportName.IsMatch(f.Name) && f.LastWriteTime < before) keys.Add(ReportKey(f.Name));
            }
            catch { }
            MarkSeen(p, keys);
        }

        // launcher.log: each report file of the game a verdict found (its name and kind: no folder).
        public static void LogReports(Paths p, RunVerdict v, string when)
        {
            foreach (var r in v.Reports)
                Log(p, "report: " + when + ": the game's report file " + r.Name + " (" + Clip(Regex.Replace(r.Get("kind"), @"[^A-Za-z0-9 :_-]", ""), 40) +
                       (r.After ? "; the game went on afterwards" : "") + ")");
        }
        public static string CodeText(int c)
        {
            return c >= 0 && c < 0x10000 ? c.ToString(CultureInfo.InvariantCulture) : "0x" + ((uint)c).ToString("X8", CultureInfo.InvariantCulture);
        }

        // ---- reading logs ----
        static byte[] ReadBytes(Stream s, int n)
        {
            var b = new byte[n];
            int got = 0, r;
            while (got < n && (r = s.Read(b, got, n - got)) > 0) got += r;
            if (got < n) Array.Resize(ref b, got);
            return b;
        }

        // A log's lines: each one UTF-8 when it is, else in Windows' own code page (the game writes paths through
        // both), without NULs. Of a huge log, the first 16 MB and the last 48 MB. Open while the game writes it.
        public static List<string> ReadLines(string path)
        {
            var lines = new List<string>();
            if (!File.Exists(path)) return lines;
            const long H = 16L << 20, Tl = 48L << 20;
            byte[] head, tail = null;
            long len;
            using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            {
                len = f.Length;
                if (len <= H + Tl) head = ReadBytes(f, (int)len);
                else { head = ReadBytes(f, (int)H); f.Seek(len - Tl, SeekOrigin.Begin); tail = ReadBytes(f, (int)Tl); }
            }
            Split(head, lines, false);
            if (tail != null)
            {
                lines.Add("[... " + ((len - H - Tl) >> 20) + " MB of the log left out ...]");
                Split(tail, lines, true);
            }
            return lines;
        }

        static void Split(byte[] b, List<string> into, bool skipFirst)
        {
            int start = 0;
            if (skipFirst) { int nl = Array.IndexOf(b, (byte)'\n'); start = nl < 0 ? b.Length : nl + 1; }
            while (start < b.Length)
            {
                int nl = Array.IndexOf(b, (byte)'\n', start);
                int end = nl < 0 ? b.Length : nl, e = end;
                if (e > start && b[e - 1] == '\r') e--;
                into.Add(Decode(b, start, e - start));
                start = end + 1;
            }
        }

        static string Decode(byte[] b, int at, int n)
        {
            bool high = false, nul = false;
            for (int i = at; i < at + n; i++) { if (b[i] >= 0x80) high = true; else if (b[i] == 0) nul = true; }
            string s;
            if (!high) s = Encoding.ASCII.GetString(b, at, n);
            else
            {
                try { s = Utf8Strict.GetString(b, at, n); }
                catch (DecoderFallbackException) { s = Encoding.Default.GetString(b, at, n); }
            }
            return nul ? s.Replace("\0", "") : s;
        }

        static string ReadText(string path)
        {
            using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            using (var r = new StreamReader(f, Encoding.UTF8, true)) return r.ReadToEnd().Replace("\0", "");
        }

        static string Tail(string path, int count)
        {
            var lines = ReadLines(path);
            var sb = new StringBuilder();
            int from = Math.Max(0, lines.Count - count);
            if (from > 0) sb.Append("[... ").Append(from).Append(" lines left out ...]\r\n");
            for (int i = from; i < lines.Count; i++) sb.Append(lines[i].Length > 2000 ? lines[i].Substring(0, 2000) + " [...]" : lines[i]).Append("\r\n");
            return sb.ToString();
        }

        // The parts of a log that matter, when the whole is too long: the start (version, graphics card, settings),
        // every crash and freeze report whole, the lines naming the PC's parts and settings wherever they are, and the
        // end. What is left out is counted where it was.
        public static string Excerpt(List<string> lines, long fullChars, int head, int tail)
        {
            long total = 0;
            foreach (var l in lines) total += l.Length + 2;
            var keep = new bool[lines.Count];
            if (total <= fullChars) for (int i = 0; i < keep.Length; i++) keep[i] = true;
            else
            {
                for (int i = 0; i < Math.Min(head, lines.Count); i++) keep[i] = true;
                for (int i = Math.Max(0, lines.Count - tail); i < lines.Count; i++) keep[i] = true;
                for (int i = 0; i < lines.Count; i++)
                {
                    string l = lines[i];
                    if (l.Length == 0 || l[0] != '[') continue;
                    if (l.StartsWith("[CRASH] code=", StringComparison.Ordinal) || l.StartsWith("[ABORT]", StringComparison.Ordinal))
                        for (int j = Math.Max(0, i - 30); j < Math.Min(lines.Count, i + 200); j++) keep[j] = true;
                    else if (HangLine.IsMatch(l))
                        for (int j = i; j < lines.Count && j < i + 8000; j++)
                        {
                            keep[j] = true;
                            if (lines[j].StartsWith("[HANG] end of report", StringComparison.Ordinal)) break;
                        }
                    else if (l.StartsWith("[CRASH]", StringComparison.Ordinal) || l.StartsWith("[HANG]", StringComparison.Ordinal) || KeyLine.IsMatch(l)) keep[i] = true;
                }
            }
            var sb = new StringBuilder();
            int gap = 0;
            for (int i = 0; i < lines.Count; i++)
            {
                if (!keep[i]) { gap++; continue; }
                if (gap > 0) { sb.Append("[... ").Append(gap).Append(" lines left out ...]\r\n"); gap = 0; }
                string l = lines[i];
                sb.Append(l.Length > 2000 ? l.Substring(0, 2000) + " [...]" : l).Append("\r\n");
            }
            if (gap > 0) sb.Append("[... ").Append(gap).Append(" lines left out ...]\r\n");
            return sb.ToString();
        }

        // ---- the report ----
        // The folder a report keeps as %INSTALL%: the install folder, or a bare GT5 folder by itself.
        public static string InstallDir(Paths p)
        {
            return p.Root != null && (File.Exists(Path.Combine(p.Root, "update.ps1")) || File.Exists(Path.Combine(p.Root, "setup.ps1"))) ? p.Root : p.Gt5;
        }

        // The report as one ZIP named GT5-report-<date>-<time>.zip in dir (null: the desktop, else GT5\logs\reports);
        // its path. sc null: this PC's names and folders are taken out.
        public static string Save(Paths p, RunVerdict v, string dir, Scrubber sc)
        {
            if (sc == null) sc = Scrubber.ThisPc(InstallDir(p));
            if (string.IsNullOrEmpty(dir))
            {
                try { dir = Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory); } catch { dir = ""; }
                if (dir == "" || !Directory.Exists(dir)) dir = Path.Combine(p.Logs, "reports");
            }
            Directory.CreateDirectory(dir);
            string name = "GT5-report-" + DateTime.Now.ToString("yyyy-MM-dd-HHmm", CultureInfo.InvariantCulture);
            string zip = Path.Combine(dir, name + ".zip");
            for (int n = 2; File.Exists(zip); n++) zip = Path.Combine(dir, name + "-" + n + ".zip");
            // The details of the run from its log (a freeze seen while the game ran has only its kind), and the game's
            // own report files of the run (RunReports).
            var d = Classify(Path.Combine(p.Logs, "play.err"), v.Code, v.Seconds);
            if (v.Kind != RunEnd.Fine && d.Kind != v.Kind) { d.Kind = v.Kind; }
            d.Reports.AddRange(RunReports(p, v));
            d.Note = v.Note;
            string tmp = Path.Combine(Path.GetTempPath(), "GT5-report-" + Guid.NewGuid().ToString("N") + ".zip");
            try
            {
                // A few MB at most: smaller parts of the logs until it fits.
                long[][] budgets = { new long[] { 3000000, 1500, 5000 }, new long[] { 1000000, 800, 2500 }, new long[] { 300000, 300, 1000 } };
                foreach (var b in budgets)
                {
                    MiniZip.Write(tmp, Entries(p, d, sc, b[0], (int)b[1], (int)b[2]));
                    if (new FileInfo(tmp).Length <= (6L << 20)) break;
                }
                File.Copy(tmp, zip, false);
            }
            finally { try { File.Delete(tmp); } catch { } }
            return zip;
        }

        static List<KeyValuePair<string, byte[]>> Entries(Paths p, RunVerdict v, Scrubber sc, long full, int head, int tail)
        {
            var e = new List<KeyValuePair<string, byte[]>>();
            Action<string, string> add = delegate (string n, string text)
            {
                e.Add(new KeyValuePair<string, byte[]>(n, Encoding.UTF8.GetBytes(sc.Apply(text))));
            };
            add("README.txt", Readme);
            add("summary.txt", Summary(p, v));
            // The game's own report files of the run (logs\freeze_*.txt / crash_*.txt), each within a third of the
            // log's room.
            foreach (var r in v.Reports)
            {
                try { if (File.Exists(r.FullPath)) add(r.Name, Bounded(ReadLines(r.FullPath), full / 3)); } catch { }
            }
            foreach (var n in new[] { "play.err", "play.out", "play.prev.err" })
            {
                string f = Path.Combine(p.Logs, n);
                if (!File.Exists(f)) continue;
                bool main = n == "play.err";
                add(n + ".txt", Excerpt(ReadLines(f), main ? full : full / 3, main ? head : head / 2, main ? tail : tail / 3));
            }
            if (File.Exists(p.Settings)) // (a LAN player's internet address left out too; one of a home network, 192.168.x and the like, says nothing)
                add("settings.txt", InternetIp.Replace(Secret.Replace(ReadText(p.Settings), "$1$2=<removed>"), "<ip>"));
            if (File.Exists(p.VersionFile)) add("version.txt", ReadText(p.VersionFile));
            // The game version, DLC, Master Mod and rebuild jobs too: a black screen or a stop after one of those is
            // explained by them, not by the game's own log (#69, 2 Dec 2026: an update whose rebuild missed its code).
            // install.log: GT5-Installer.bat's own log, copied here when an install stops or ends.
            // install_mod*.log: a mod, its add-on (the GT5 Sound mod) and taking them out (#170: the Sound mod went on after
            // a game update had gone over the Master Mod, and no log in the report said when).
            foreach (var n in new[] { "launcher.log", "update.log", "prepare.log", "game_version.log", "install_pkg.log",
                                      "master_mod.log", "install_mod.log", "install_mod-addon.log", "install_mod-remove.log",
                                      "setup.log", "setup-back.log", "version_change.log", "install.log" })
            {
                string f = Path.Combine(p.Logs, n);
                if (File.Exists(f)) add(n + ".txt", Tail(f, 1500));
            }
            string check = Path.Combine(p.Root ?? p.Gt5, ".gt5", "pc-check.json");
            if (File.Exists(check)) add("pc-check.txt", ReadText(check));
            // An online party's link (Online parties page): its log, with the internet addresses left out (127.x stays).
            string link = Path.Combine(p.Root ?? p.Gt5, ".gt5", "party", "link.log");
            if (File.Exists(link)) add("party_link.txt", Regex.Replace(Tail(link, 1500), @"\b(?!127\.)\d{1,3}\.\d{1,3}\.\d{1,3}\.\d{1,3}\b", "<ip>"));
            return e;
        }

        // A report file within chars characters: whole when it fits, else its start (the header and the first sections:
        // two thirds) and its end (a third), what is left out counted where it was.
        static string Bounded(List<string> lines, long chars)
        {
            var cut = new List<string>(lines.Count);
            foreach (var l in lines) cut.Add(l.Length > 2000 ? l.Substring(0, 2000) + " [...]" : l);
            long total = 0;
            foreach (var l in cut) total += l.Length + 2;
            int a = cut.Count, b = cut.Count;
            if (total > chars)
            {
                long n = 0;
                a = 0;
                while (a < cut.Count && n + cut[a].Length + 2 <= chars * 2 / 3) n += cut[a++].Length + 2;
                n = 0;
                while (b > a && n + cut[b - 1].Length + 2 <= chars / 3) n += cut[--b].Length + 2;
            }
            var sb = new StringBuilder();
            for (int i = 0; i < a; i++) sb.Append(cut[i]).Append("\r\n");
            if (b > a) sb.Append("[... ").Append(b - a).Append(" lines left out ...]\r\n");
            for (int i = b; i < cut.Count; i++) sb.Append(cut[i]).Append("\r\n");
            return sb.ToString();
        }

        const string Readme =
            "GT5 PC problem report\r\n" +
            "Made by the GT5 launcher from this PC's game logs. Before anything was written, the Windows user name was\r\n" +
            "replaced by <user>, the PC's name by <pc>, the user's folder by %USER%, the game's folder by %INSTALL% and\r\n" +
            "every other folder by <folder>. No save data, game files or shader cache are in it. Open the files to\r\n" +
            "check them before you share it. Nothing was sent anywhere: you attach this file to a report yourself.\r\n" +
            "\r\n" +
            "GT5 PC 问题报告\r\n" +
            "由 GT5 启动器根据这台电脑的游戏日志生成。写入前，Windows 用户名已替换为 <user>，电脑名替换为 <pc>，用户文件夹\r\n" +
            "替换为 %USER%，游戏文件夹替换为 %INSTALL%，其他文件夹替换为 <folder>。不含存档、游戏文件或着色器缓存。分享前\r\n" +
            "可以打开文件检查。没有发送任何内容：请你自己把这个文件附加到报告中。\r\n";

        static string Summary(Paths p, RunVerdict v)
        {
            var sb = new StringBuilder();
            sb.Append("GT5 PC problem report, made ").Append(DateTime.Now.ToString("yyyy-MM-dd HH:mm", CultureInfo.InvariantCulture)).Append("\r\n\r\n");
            sb.Append("What happened: ").Append(v.Kind == RunEnd.Crash ? "the game stopped unexpectedly (crash)" : v.Kind == RunEnd.Freeze ? "the game stopped responding (freeze)" :
                      v.Kind == RunEnd.NoStart ? "the game didn't start properly (no picture)" :
                      v.Kind == RunEnd.Graphics ? "the graphics stopped working (the graphics card or its driver stopped; the game closed)" :
                      "saved by hand (the last run's log shows no crash or freeze)").Append("\r\n");
            if (v.Code.HasValue) sb.Append("Exit code: ").Append(CodeText(v.Code.Value)).Append("\r\n");
            if (v.Seconds >= 0) sb.Append(string.Format(CultureInfo.InvariantCulture, "Run time: {0:0} s\r\n", v.Seconds));
            sb.Append("Pictures shown: ").Append(v.Picture ? "yes" : "no").Append("\r\n");
            if (v.Windows != "") sb.Append("Windows says: ").Append(v.Windows).Append("\r\n");
            sb.Append("\r\n");
            string ver = p.InstalledVersion();
            sb.Append("Port version: ").Append(ver == "" ? "?" : ver).Append("\r\n");
            if (v.Disc != "") sb.Append("Game: ").Append(v.Disc).Append("\r\n");
            sb.Append("Windows: ").Append(WindowsName(true)).Append("\r\n");
            sb.Append("Processor: ").Append(CpuName()).Append(", ").Append(Environment.ProcessorCount).Append(" logical processors\r\n");
            sb.Append("Memory: ").Append(MemoryText()).Append("\r\n");
            foreach (var g in Graphics()) sb.Append("Graphics: ").Append(g).Append("\r\n");
            if (v.Reports.Count > 0)
            {
                sb.Append("\r\nThe game's own report files of this run (in this ZIP), newest first:\r\n");
                foreach (var r in v.Reports)
                {
                    sb.Append("  ").Append(r.Name).Append(r.After ? " (the game went on afterwards: a long stall)" : "").Append("\r\n");
                    foreach (var k in new[] { "kind", "summary", "where" })
                        if (r.Get(k) != "") sb.Append("    ").Append(k).Append(": ").Append(Clip(r.Get(k), 400)).Append("\r\n");
                }
            }
            if (v.Lines.Count > 0)
            {
                sb.Append("\r\nFrom the log:\r\n");
                foreach (var l in v.Lines) sb.Append("  ").Append(l).Append("\r\n");
            }
            return sb.ToString();
        }

        // ---- the PC's parts (nothing that names the PC or its user) ----
        public static string WindowsName(bool build)
        {
            try
            {
                using (var k = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Microsoft\Windows NT\CurrentVersion"))
                {
                    string name = Convert.ToString(k.GetValue("ProductName")), ver = Convert.ToString(k.GetValue("DisplayVersion")), cb = Convert.ToString(k.GetValue("CurrentBuild"));
                    object ubr = k.GetValue("UBR");
                    int b;
                    if (int.TryParse(cb, out b) && b >= 22000) name = name.Replace("Windows 10", "Windows 11");   // Windows 11 still says 10 there
                    string s = (name + " " + ver).Trim();
                    if (build) s += " (build " + cb + (ubr != null ? "." + Convert.ToString(ubr, CultureInfo.InvariantCulture) : "") + ")";
                    return s;
                }
            }
            catch { return Environment.OSVersion.VersionString; }
        }

        public static string CpuName()
        {
            try
            {
                using (var k = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(@"HARDWARE\DESCRIPTION\System\CentralProcessor\0"))
                    if (k != null) return Regex.Replace(Convert.ToString(k.GetValue("ProcessorNameString")), @"\s+", " ").Trim();
            }
            catch { }
            return "?";
        }

        [StructLayout(LayoutKind.Sequential)]
        class MemStatus { public uint Length = 64, Load; public ulong Total, Avail, TotalPage, AvailPage, TotalVirtual, AvailVirtual, AvailExtended; }
        [DllImport("kernel32.dll")] [return: MarshalAs(UnmanagedType.Bool)] static extern bool GlobalMemoryStatusEx([In, Out] MemStatus m);
        static string MemoryText()
        {
            try
            {
                var m = new MemStatus();
                if (GlobalMemoryStatusEx(m)) return string.Format(CultureInfo.InvariantCulture, "{0:0.0} GB, {1:0.0} GB free now", m.Total / 1073741824.0, m.Avail / 1073741824.0);
            }
            catch { }
            return "?";
        }

        // Each graphics card with its driver version (Windows' list of display drivers), else the names DXGI gives.
        static List<string> Graphics()
        {
            var r = new List<string>();
            try
            {
                using (var cls = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}"))
                    if (cls != null)
                        foreach (var sub in cls.GetSubKeyNames())
                        {
                            if (!Regex.IsMatch(sub, @"^\d{4}$")) continue;
                            try
                            {
                                using (var k = cls.OpenSubKey(sub))
                                {
                                    string desc = k == null ? "" : Convert.ToString(k.GetValue("DriverDesc")), ver = k == null ? "" : Convert.ToString(k.GetValue("DriverVersion"));
                                    if (desc == "") continue;
                                    string s = desc + (ver != "" ? " (driver " + ver + ")" : "");
                                    if (!r.Contains(s)) r.Add(s);
                                }
                            }
                            catch { }
                        }
            }
            catch { }
            if (r.Count == 0) try { r.AddRange(GpuInfo.Read().Names); } catch { }
            return r;
        }

        static string Clip(string s, int n) { s = (s ?? "").Trim(); return s.Length > n ? s.Substring(0, n) : s; }

        // GitHub's new-issue form for a problem, with a title and the version and the PC's parts filled in, and when the
        // game left a report file of its own, a few words from its header (NoteText), else the log's own lines saying where
        // it stopped (CrashText). Nothing else goes in the link: no path, no name.
        public static string IssueUrl(Paths p, RunVerdict v, GpuInfo g)
        {
            string title = v.Kind == RunEnd.Freeze ? "The game froze" : v.Kind == RunEnd.NoStart ? "The game didn't start" :
                           v.Kind == RunEnd.Graphics ? "The graphics stopped working" : "The game stopped unexpectedly";
            string bare = Repo + "/issues/new?template=2-problem.yml&title=" + Uri.EscapeDataString("[Problem] " + title);
            string gpu = "";
            if (g != null) foreach (var n in g.Names) if (n.IndexOf("Microsoft Basic", StringComparison.OrdinalIgnoreCase) < 0) { gpu = n; break; }
            string ver = Clip(p.InstalledVersion(), 60), hw = Clip(CpuName(), 80) + ", " + Clip(gpu, 80) + ", " + Clip(WindowsName(false), 60);
            // Anything the scrubber would change (a name of this PC in a version line, say): the title alone.
            var sc = Scrubber.ThisPc(InstallDir(p));
            string filled = ver + "\n" + hw;
            if (sc.Apply(filled) != filled) return bare;
            string url = bare + "&version=" + Uri.EscapeDataString(ver) + "&hardware=" + Uri.EscapeDataString(hw) + "&what=";
            // The note's words, shorter (or none) while the link is longer than 2000 characters (what every browser and
            // Windows' own hand-over of a link take whole).
            string note = NoteText(sc, RunReports(p, v)), from = "From the game's own report file:\n";
            if (note == "") { note = CrashText(sc, v); from = "From the game's log:\n"; }
            foreach (int keep in new[] { 600, 300, 0 })
            {
                string n = note.Length > keep ? note.Substring(0, keep) : note;
                string what = title + ".\n\n" + (n != "" ? from + n.TrimEnd('\n') + "\n\n" : "") + "What I was doing:\n";
                string full = url + Uri.EscapeDataString(what);
                if (full.Length <= 2000 || keep == 0) return full;
            }
            return url;
        }

        // The log's lines that name the place a crash happened ([CRASH], [ABORT], [sweep], and [exit]: who ended the
        // process), through the scrubber, anything like a path left out; 600 characters at most. An address and the
        // version are enough to name the function, and half of the reports sent from this form come without a ZIP.
        static string CrashText(Scrubber sc, RunVerdict v)
        {
            if (v.Kind != RunEnd.Crash) return "";
            var sb = new StringBuilder();
            foreach (var l in v.Lines)
            {
                if (!l.StartsWith("[CRASH]", StringComparison.Ordinal) && !l.StartsWith("[ABORT]", StringComparison.Ordinal) &&
                    !l.StartsWith("[sweep]", StringComparison.Ordinal) && !l.StartsWith("[exit]", StringComparison.Ordinal)) continue;
                string t = Regex.Replace(sc.Apply(l), @"[\x00-\x1F\x7F]", " ");
                t = Clip(Regex.Replace(PathWord.Replace(t, "<path>"), @"\s+", " ").Trim(), l[1] == 'e' ? 300 : 120);
                if (t.EndsWith("]", StringComparison.Ordinal)) continue;   // a mark with nothing after it
                if (sb.Length + t.Length > 580) break;
                sb.Append(t).Append('\n');
            }
            return sb.ToString();
        }

        // The newest report file that says how the run ended: its kind, summary, where, renderer and release, one a line,
        // through the scrubber, anything like a path left out; 600 characters at most. "" when there is none.
        static string NoteText(Scrubber sc, List<GameReport> reports)
        {
            foreach (var r in reports)
            {
                if (r.After) continue;
                var sb = new StringBuilder();
                foreach (var k in new[] { "kind", "summary", "where", "renderer", "release" })
                {
                    string val = Regex.Replace(sc.Apply(r.Get(k)), @"[\x00-\x1F\x7F]", " ");
                    val = Regex.Replace(PathWord.Replace(val, "<path>"), @"\s+", " ");
                    // [fzlead] "where" may now start with the renderer, the FIFO walker or the drawing thread before
                    // guest thread 1: 280 keeps both in (kind + summary + where + renderer + release stay under 600).
                    val = Clip(val, k == "where" ? 280 : k == "summary" ? 200 : 60);
                    if (val != "") sb.Append(k).Append(": ").Append(val).Append('\n');
                }
                string s = sb.ToString();
                return s.Length > 600 ? s.Substring(0, 600) : s;
            }
            return "";
        }

        // ---- the seen list and the launcher's own log ----
        static string SeenFile(Paths p) { return Path.Combine(p.Root ?? p.Gt5, ".gt5", "report-seen.txt"); }
        public static bool Seen(Paths p, string key)
        {
            if (string.IsNullOrEmpty(key)) return false;
            try { foreach (var l in File.ReadAllLines(SeenFile(p))) if (l.Trim() == key) return true; } catch { }
            return false;
        }
        static HashSet<string> SeenKeys(Paths p)
        {
            var s = new HashSet<string>();
            try { foreach (var l in File.ReadAllLines(SeenFile(p))) if (l.Trim() != "") s.Add(l.Trim()); } catch { }
            return s;
        }
        public static void MarkSeen(Paths p, string key)
        {
            MarkSeen(p, new List<string> { key });
        }
        // A run's line used or dismissed: the run, and the game's report files of it.
        public static void MarkSeen(Paths p, RunVerdict v)
        {
            var keys = new List<string> { v.Key };
            foreach (var r in RunReports(p, v)) keys.Add(ReportKey(r.Name));
            MarkSeen(p, keys);
        }
        // (60 kept: a run and its up to 3 report files, and up to 10 report files at once marked at a new run's start.)
        public static void MarkSeen(Paths p, List<string> keys)
        {
            try
            {
                var all = new List<string>();
                try { all.AddRange(File.ReadAllLines(SeenFile(p))); } catch { }
                int was = all.Count;
                foreach (var key in keys) if (!string.IsNullOrEmpty(key) && !all.Contains(key)) all.Add(key);
                if (all.Count == was) return;
                if (all.Count > 60) all.RemoveRange(0, all.Count - 60);
                Directory.CreateDirectory(Path.GetDirectoryName(SeenFile(p)));
                File.WriteAllLines(SeenFile(p), all.ToArray());
            }
            catch { }
        }

        // GT5\logs\launcher.log: what the launcher saw of each run (start, end, exit code), a few lines a run; it goes
        // into the report.
        public static void Log(Paths p, string line)
        {
            try
            {
                Directory.CreateDirectory(p.Logs);
                string f = Path.Combine(p.Logs, "launcher.log");
                if (File.Exists(f) && new FileInfo(f).Length > 256 * 1024)
                {
                    var all = File.ReadAllLines(f);
                    var keep = new string[all.Length / 2];
                    Array.Copy(all, all.Length - keep.Length, keep, 0, keep.Length);
                    File.WriteAllLines(f, keep);
                }
                File.AppendAllText(f, DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture) + "  " + line + "\r\n");
            }
            catch { }
        }
    }

    // What a report may hold: the game's folder becomes %INSTALL%, the Windows user's folder %USER% (also any other
    // Users\<name> folder, as in a log from another PC), Windows' and the program folders their usual names, any other
    // folder <folder> (the file name stays: a crash names its DLL), and the Windows user name and this PC's name
    // anywhere else <user> and <pc>; e-mail addresses go, and a person's name in a device name ("Anna's AirPods").
    class Scrubber
    {
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern int GetShortPathName(string l, StringBuilder s, int n);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern int GetLongPathName(string s, StringBuilder l, int n);
        const string Seg = @"[^\\/:*?""<>|\r\n\t]+";                // a folder's name (spaces allowed)
        // What follows the last separator, to a quote, a comma, the end of the line or the next path: a file name (and
        // the log's words after it), or a folder's last name, which goes whole, spaces and all.
        const string Last = @"((?:(?![A-Za-z]:[\\/])[^\\/:*?""'<>|\r\n\t,;)])*)";
        const string End = @"(?=[\\/""'<>|:;,)\]\s]|$)";              // where a folder's name ends
        const RegexOptions Opt = RegexOptions.IgnoreCase | RegexOptions.CultureInvariant;
        // User names that are also words of the logs: replaced in paths only.
        static readonly string[] Common = { "user", "users", "admin", "administrator", "owner", "pc", "game", "player", "guest", "default", "public", "test", "home", "windows", "gt5" };
        static readonly Regex FileName = new Regex(@"^[^.]*[^.\s]\.[A-Za-z0-9]{1,8}(?![A-Za-z0-9])");
        static readonly Regex Possessive = new Regex(@"(?<![A-Za-z0-9])\p{Lu}[\p{L}\p{N}_.-]*['’]s(?![A-Za-z0-9])");
        readonly List<KeyValuePair<Regex, MatchEvaluator>> rules = new List<KeyValuePair<Regex, MatchEvaluator>>();

        public static Scrubber ThisPc(string install)
        {
            var pcs = new List<string>();
            string user = "", profile = "";
            try { pcs.Add(Environment.MachineName); } catch { }
            try { pcs.Add(Dns.GetHostName()); } catch { }
            try
            {
                string d = Environment.UserDomainName;
                if (!string.IsNullOrEmpty(d) && !d.Equals("WORKGROUP", StringComparison.OrdinalIgnoreCase) && !d.Equals("AzureAD", StringComparison.OrdinalIgnoreCase)) pcs.Add(d);
            }
            catch { }
            try { user = Environment.UserName; } catch { }
            try { profile = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile); } catch { }
            return new Scrubber(install, profile, user, pcs.ToArray());
        }

        public Scrubber(string install, string profile, string user, string[] pcs)
        {
            foreach (var f in Forms(install)) Folder(f, "%INSTALL%");
            foreach (var f in Forms(profile)) Folder(f, "%USER%");
            Add(@"(?:(?<![A-Za-z0-9])[A-Za-z]:)?[\\/]+Users[\\/]+" + Seg, "%USER%");   // also /c/Users/<name> (Git's shell)
            Add(@"%USER%[\\/]+AppData[\\/]+Local[\\/]+Temp" + End, "%TEMP%");
            Add(@"%USER%[\\/]+AppData[\\/]+Local" + End, "%LOCALAPPDATA%");
            Add(@"%USER%[\\/]+AppData[\\/]+Roaming" + End, "%APPDATA%");
            // Folders inside the user's own: <folder> (Desktop, Downloads and the like by name), the file name kept.
            Add(@"(%USER%|%TEMP%|%LOCALAPPDATA%|%APPDATA%)((?:[\\/]+" + Seg + @")*)[\\/]+" + Last, InUserFolder);
            Add(@"(?<![A-Za-z0-9])[A-Za-z]:[\\/]+Windows" + End, "%WINDIR%");
            Add(@"(?<![A-Za-z0-9])[A-Za-z]:[\\/]+Program Files \(x86\)" + End, "%ProgramFiles(x86)%");
            Add(@"(?<![A-Za-z0-9])[A-Za-z]:[\\/]+Program Files" + End, "%ProgramFiles%");
            Add(@"(?<![A-Za-z0-9])[A-Za-z]:[\\/]+ProgramData" + End, "%ProgramData%");
            // Any other folder, on a drive or a network share.
            Add(@"(?<![A-Za-z0-9])[A-Za-z]:[\\/]+(?:" + Seg + @"[\\/]+)*" + Last, KeepFile);
            Add(@"(?<![\\/A-Za-z0-9%:])[\\/]{2}(?![?.][\\/])[^\\/:*?""<>|\r\n\t ]+[\\/]+(?:" + Seg + @"[\\/]+)*" + Last, KeepFile);
            var leaf = Path.GetFileName((profile ?? "").TrimEnd('\\', '/'));
            Name(user, "<user>");
            if (!string.Equals(leaf, user, StringComparison.OrdinalIgnoreCase)) Name(leaf, "<user>");
            foreach (var pc in pcs) Name(pc, "<pc>");
            // (Only from the start of a word: tried at every letter of a long run it took seconds on some logs.)
            Add(@"(?<![A-Za-z0-9._%+-])[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}", "<email>");
            // A sound device or a wheel named after its owner.
            Add(@"(sound device|audio|\[wheel\]|bluetooth)[^\r\n]*", delegate (Match m) { return Possessive.Replace(m.Value, "<name>'s"); });
        }

        public string Apply(string text)
        {
            foreach (var r in rules) text = r.Key.Replace(text, r.Value);
            return text;
        }

        void Add(string pattern, string to) { Add(pattern, delegate (Match m) { return to; }); }
        void Add(string pattern, MatchEvaluator ev) { rules.Add(new KeyValuePair<Regex, MatchEvaluator>(new Regex(pattern, Opt), ev)); }

        // A folder's path as a pattern: either slash, doubled ones too (as in JSON), any case.
        void Folder(string path, string to)
        {
            var parts = path.Split(new[] { '\\', '/' }, StringSplitOptions.RemoveEmptyEntries);
            if (parts.Length < 2) return;   // a drive alone is no folder of ours
            var sb = new StringBuilder(@"(?<![A-Za-z0-9])");
            for (int i = 0; i < parts.Length; i++) { if (i > 0) sb.Append(@"[\\/]+"); sb.Append(Regex.Escape(parts[i])); }
            Add(sb.Append(End).ToString(), to);
        }

        // The path as given, its short (8.3) and long forms: longest first.
        static List<string> Forms(string path)
        {
            var r = new List<string>();
            if (string.IsNullOrEmpty(path)) return r;
            string p = path.TrimEnd('\\', '/');
            if (p.Length < 3) return r;
            r.Add(p);
            try { var sb = new StringBuilder(1024); if (GetShortPathName(p, sb, sb.Capacity) > 0) { string s = sb.ToString().TrimEnd('\\'); if (!r.Contains(s)) r.Add(s); } } catch { }
            try { var sb = new StringBuilder(1024); if (GetLongPathName(p, sb, sb.Capacity) > 0) { string s = sb.ToString().TrimEnd('\\'); if (!r.Contains(s)) r.Add(s); } } catch { }
            r.Sort(delegate (string a, string b) { return b.Length - a.Length; });
            return r;
        }

        // A name anywhere, as a whole word (a name in another script: wherever it is).
        void Name(string n, string to)
        {
            n = (n ?? "").Trim();
            if (n.Length < 2 || Array.IndexOf(Common, n.ToLowerInvariant()) >= 0) return;
            bool ascii = true;
            foreach (char c in n) if (c >= 0x80) ascii = false;
            string pat = Regex.Escape(n);
            Add(ascii ? @"(?<![A-Za-z0-9])" + pat + @"(?![A-Za-z0-9])" : pat, to);
        }

        // A path in the user's own folders: the folder token, a well-known folder by name, <folder> for the rest, and
        // the file name.
        static readonly string[] UserFolders = { "desktop", "documents", "downloads", "onedrive", "pictures", "videos", "music", "saved games" };
        static string InUserFolder(Match m)
        {
            string last = m.Groups[3].Value;
            var dirs = m.Groups[2].Value.Split(new[] { '\\', '/' }, StringSplitOptions.RemoveEmptyEntries);
            var sb = new StringBuilder(m.Groups[1].Value);
            int i = 0;
            if (dirs.Length > 0 && Array.IndexOf(UserFolders, dirs[0].Trim().ToLowerInvariant()) >= 0) { sb.Append('\\').Append(dirs[0].Trim()); i = 1; }
            bool file = FileName.IsMatch(last);
            if (i < dirs.Length || (!file && last != "")) sb.Append("\\<folder>");
            if (file) sb.Append('\\').Append(last);
            return sb.ToString();
        }

        // <folder>, with the file name when the path ends in one.
        static string KeepFile(Match m)
        {
            string last = m.Groups[1].Value;
            if (FileName.IsMatch(last)) return "<folder>\\" + last;
            return last.Length == 0 ? "<folder>\\" : "<folder>";
        }
    }

    // A ZIP file (deflate) made with what .NET Framework's System.dll has: the launcher is built with no other library.
    // And Names lists a zip's entries from its central directory only (a big zip isn't read through); no ZIP64:
    // that reads as null.
    static class MiniZip
    {
        static void ReadAll(Stream s, byte[] b, int n)
        {
            int got = 0, k;
            while (got < n && (k = s.Read(b, got, n - got)) > 0) got += k;
            if (got != n) throw new EndOfStreamException();
        }

        // Each entry: [method, crc, packed size, size, local header offset, flags]; its name in names.
        static List<long[]> Central(FileStream fs, List<string> names)
        {
            long len = fs.Length;
            if (len < 22) return null;
            int tail = (int)Math.Min(len, 22 + 65535);
            var buf = new byte[tail];
            fs.Seek(len - tail, SeekOrigin.Begin);
            ReadAll(fs, buf, tail);
            int at = -1;
            for (int i = tail - 22; i >= 0; i--) if (BitConverter.ToUInt32(buf, i) == 0x06054b50u) { at = i; break; }
            if (at < 0) return null;
            int count = BitConverter.ToUInt16(buf, at + 10);
            uint size = BitConverter.ToUInt32(buf, at + 12), start = BitConverter.ToUInt32(buf, at + 16);
            if (count == 0xFFFF || start == 0xFFFFFFFFu || (long)start + size > len || size > 32 * 1024 * 1024) return null;
            var cd = new byte[size];
            fs.Seek(start, SeekOrigin.Begin);
            ReadAll(fs, cd, (int)size);
            var r = new List<long[]>();
            int p = 0;
            for (int k = 0; k < count; k++)
            {
                if (p + 46 > cd.Length || BitConverter.ToUInt32(cd, p) != 0x02014b50u) return null;
                int flags = BitConverter.ToUInt16(cd, p + 8), method = BitConverter.ToUInt16(cd, p + 10);
                int n = BitConverter.ToUInt16(cd, p + 28), e = BitConverter.ToUInt16(cd, p + 30), c = BitConverter.ToUInt16(cd, p + 32);
                if (p + 46 + n > cd.Length) return null;
                var enc = (flags & 0x800) != 0 ? Encoding.UTF8 : Encoding.GetEncoding(437);
                names.Add(enc.GetString(cd, p + 46, n).Replace('\\', '/'));
                r.Add(new long[] { method, BitConverter.ToUInt32(cd, p + 16), BitConverter.ToUInt32(cd, p + 20), BitConverter.ToUInt32(cd, p + 24),
                                   BitConverter.ToUInt32(cd, p + 42), flags });
                p += 46 + n + e + c;
            }
            return r;
        }

        public static List<string> Names(string path)
        {
            try
            {
                using (var fs = File.OpenRead(path))
                {
                    var names = new List<string>();
                    return Central(fs, names) == null ? null : names;
                }
            }
            catch { return null; }
        }

        static uint[] table;
        static uint Crc(byte[] d)
        {
            if (table == null)
            {
                var t = new uint[256];
                for (uint n = 0; n < 256; n++) { uint c = n; for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[n] = c; }
                table = t;
            }
            uint crc = 0xFFFFFFFFu;
            foreach (byte b in d) crc = table[(crc ^ b) & 0xFF] ^ (crc >> 8);
            return crc ^ 0xFFFFFFFFu;
        }

        public static void Write(string path, List<KeyValuePair<string, byte[]>> files)
        {
            DateTime now = DateTime.Now;
            ushort time = (ushort)((now.Hour << 11) | (now.Minute << 5) | (now.Second / 2));
            ushort date = (ushort)(((now.Year - 1980) << 9) | (now.Month << 5) | now.Day);
            using (var fs = new FileStream(path, FileMode.Create, FileAccess.Write))
            using (var w = new BinaryWriter(fs))
            using (var cd = new MemoryStream())
            using (var c = new BinaryWriter(cd))
            {
                foreach (var f in files)
                {
                    byte[] name = Encoding.UTF8.GetBytes(f.Key), data = f.Value, packed;
                    using (var ms = new MemoryStream())
                    {
                        using (var ds = new System.IO.Compression.DeflateStream(ms, System.IO.Compression.CompressionMode.Compress, true)) ds.Write(data, 0, data.Length);
                        packed = ms.ToArray();
                    }
                    ushort method = 8;
                    if (packed.Length >= data.Length) { packed = data; method = 0; }
                    uint crc = Crc(data), at = (uint)fs.Position;
                    // local header, flag 0x800: the name is UTF-8
                    w.Write(0x04034b50u); w.Write((ushort)20); w.Write((ushort)0x800); w.Write(method); w.Write(time); w.Write(date);
                    w.Write(crc); w.Write((uint)packed.Length); w.Write((uint)data.Length); w.Write((ushort)name.Length); w.Write((ushort)0);
                    w.Write(name); w.Write(packed);
                    w.Flush();
                    c.Write(0x02014b50u); c.Write((ushort)20); c.Write((ushort)20); c.Write((ushort)0x800); c.Write(method); c.Write(time); c.Write(date);
                    c.Write(crc); c.Write((uint)packed.Length); c.Write((uint)data.Length); c.Write((ushort)name.Length); c.Write((ushort)0); c.Write((ushort)0);
                    c.Write((ushort)0); c.Write((ushort)0); c.Write(0u); c.Write(at); c.Write(name);
                }
                c.Flush();
                uint start = (uint)fs.Position;
                byte[] dir = cd.ToArray();
                w.Write(dir);
                w.Write(0x06054b50u); w.Write((ushort)0); w.Write((ushort)0); w.Write((ushort)files.Count); w.Write((ushort)files.Count);
                w.Write((uint)dir.Length); w.Write(start); w.Write((ushort)0);
            }
        }
    }
}
