// Online parties from the lobby (a small service on the net): GT5Link.exe joins one and carries the game's LAN play between the members' PCs.
// The game plays as 127.77.0.<player> through .gt5\party\play-party.bat, which is play.bat with the party's LAN values after its settings.bat
// line (settings.bat sets the launcher's own, so the environment can't carry them). GT5Link runs hidden on its own: the launcher can close and
// open again and finds it by link.run (process id and start time). Leaving is its quit file.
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
    class Party
    {
        readonly Hub A;
        Paths P { get { return A.P; } }
        Settings S { get { return A.S; } }
        public Party(Hub a) { A = a; }
        public event Action Changed = delegate { };              // the party, or the list

        const string LobbyDefault = "https://gt5-lobby.lack-age-im.workers.dev";
        public string Lobby { get { string u = Environment.GetEnvironmentVariable("GT5_LOBBY_URL"); return string.IsNullOrEmpty(u) ? LobbyDefault : u.TrimEnd('/'); } }
        public string Dir { get { return Path.Combine(P.Root ?? P.Gt5, ".gt5", "party"); } }
        public string At(string name) { return Path.Combine(Dir, name); }
        // Next to the launcher: build-launcher.ps1 puts both in the install folder (a bare GT5 folder has them inside it).
        static string LinkExe { get { return Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "GT5Link.exe"); } }

        public Dictionary<string, object> Status;                // link_status.json, as GT5Link writes it every second
        public string Error = "";                                // why the last one ended, or didn't begin
        Process link; bool leaving, hosting; int resumes, kicked = -1; string drawn = "";
        DispatcherTimer timer; HashSet<string> here;              // the others in the party, as last seen
        readonly Dictionary<int, DateTime> waits = new Dictionary<int, DateTime>();       // since when each member has been "connecting"

        static string Str(Dictionary<string, object> d, string k) { return ModTools.Str(d, k); }
        static int Num(Dictionary<string, object> d, string k, int dflt) { return d == null ? dflt : Js.Int(d, k, dflt); }
        static bool Yes(Dictionary<string, object> d, string k) { return ModTools.True(d, k); }
        static Dictionary<string, object> Sub(Dictionary<string, object> d, string k) { return d != null && d.ContainsKey(k) ? d[k] as Dictionary<string, object> : null; }

        bool Alive { get { try { return link != null && !link.HasExited; } catch { return false; } } }
        public bool In { get { string st = Str(Status, "state"); return (A.Look || Alive) && (st == "running" || st == "starting"); } }
        public bool Ready { get { return In && Str(Status, "state") == "running"; } }
        public bool CanKick { get { return Ready && Yes(Status, "can_kick"); } }
        public string Name { get { return Str(Status, "party"); } }
        public string Code { get { return Str(Status, "code"); } }
        public int Slot { get { return Num(Status, "slot", 0); } }
        public bool Cruise { get { return Str(Status, "kind") == "cruise"; } }
        public bool Host { get { foreach (var m in Members) if (Num(m, "slot", 0) == Slot) return Yes(m, "host"); return false; } }
        public List<Dictionary<string, object>> Members { get { return Status == null ? new List<Dictionary<string, object>>() : ModTools.Rows(Status, "members"); } }

        // The Master Mod's LAN play is what a party plays: "EU 2.11 + Master Mod 2.0.0" from its mod_installed.txt
        // (mod: GT5_2.11_Master_Mod_2.0.0_(EU-BCES00569)), and the region. Everybody in a party needs the same one.
        public string Game(out string region)
        {
            region = "";
            try
            {
                string games = Path.Combine(P.Gt5, "hdd0", "game");
                if (!Directory.Exists(games)) return "";
                foreach (string g in Directory.GetDirectories(games))
                {
                    string f = Path.Combine(g, "USRDIR", "mod_installed.txt");
                    if (!File.Exists(f)) continue;
                    foreach (string l in File.ReadAllLines(f))
                    {
                        var m = Regex.Match(l, @"^mod:\s*GT5_([0-9.]+)_Master_Mod_([0-9.]+)_\((\w+)-(\w+)\)");
                        if (!m.Success) continue;
                        string id = m.Groups[4].Value;
                        region = id.StartsWith("BCES") ? "Europe" : id.StartsWith("BCUS") ? "Americas" : id.StartsWith("BCAS") ? "Asia" : id.StartsWith("BCJS") ? "Japan" : "";
                        return m.Groups[3].Value + " " + m.Groups[1].Value + " + Master Mod " + m.Groups[2].Value;
                    }
                }
            }
            catch { }
            return "";
        }

        // The player's name as the others see it. A mod that changes car stats or replaces files of the game is on: it ends in "-mod", the
        // same name the game shows (src/gt5_carstats.cpp), at most 16 characters.
        public string Player() { string n = S.Get("PS3_USER_NAME").Trim(); return Tag(n == "" ? "Player" : n, StatsOn()); }
        bool StatsOn() { foreach (var m in A.Mods.List()) if ((m.Cars || m.Files) && A.Mods.IsOn(m)) return true; return false; }
        public static string Tag(string n, bool mod)
        {
            if (!mod || n.EndsWith("-mod")) return n;
            if (n.Length > 12) n = n.Substring(0, char.IsHighSurrogate(n[11]) ? 11 : 12);
            return n.TrimEnd() + "-mod";
        }
        public bool Hidden { get { return S.Get("GT5_PARTY_HIDE_NAME") == "1"; } }

        // -- the open parties --
        public List<Dictionary<string, object>> Open = new List<Dictionary<string, object>>();
        public string State = "...";                             // "": there are some; else what stands in their place
        bool asking; DateTime asked = DateTime.MinValue;
        public bool Watched;                                     // the list is in sight: asked for every five seconds
        public void Ask()
        {
            if (asking) return;
            asking = true; asked = DateTime.UtcNow;
            Net.Call(A, "GET", Lobby + "/api/parties", null, null, delegate (int status, Dictionary<string, object> d) { asking = false; Take(status == 200 ? d : null); });
        }
        public void Take(Dictionary<string, object> d)
        {
            if (d == null) { if (Open.Count == 0) State = T.Get("on.offline"); Changed(); return; }
            string region, mine = Game(out region); Open = ModTools.Rows(d, "parties");
            // This game's version first, then the ones with a race room open, then those with a seat left, then the newest.
            Open.Sort(delegate (Dictionary<string, object> a, Dictionary<string, object> b)
            {
                int c = (Str(b, "game") == mine).CompareTo(Str(a, "game") == mine); if (c != 0) return c;
                c = Yes(b, "room").CompareTo(Yes(a, "room")); if (c != 0) return c;
                c = Full(a).CompareTo(Full(b)); if (c != 0) return c;
                return Num(b, "since", 0).CompareTo(Num(a, "since", 0));
            });
            State = Open.Count == 0 ? T.Get("on.none") : "";
            Changed();
        }
        public static bool Full(Dictionary<string, object> p) { int s = Num(p, "slots", 0); return Yes(p, "full") || (s > 0 && Num(p, "players", 0) >= s); }
        public static bool Other(Dictionary<string, object> p, string mine) { string g = Str(p, "game"); return g != "" && mine != "" && g != mine; }

        // -- who is where --
        // A member's "play" from GT5Link: 3 in a race room, 2 in LAN Battle, 1 in the game, 0 not in it; an older link says nothing.
        static int Play(Dictionary<string, object> m) { return Num(m, "play", -1); }
        public static string Place(Dictionary<string, object> m) { int p = Play(m); return p == 3 ? T.Get("on.inroom") : p == 2 ? "LAN Battle" : p == 1 ? T.Get("on.where") : p == 0 ? T.Get("on.notin") : ""; }
        // 1: somebody here has a room open, 0: nobody has, -1: not known.
        public int Room { get { int r = -1; foreach (var m in Members) if (Num(m, "slot", 0) != Slot) { int p = Play(m); if (p == 3) return 1; if (p >= 0) r = 0; } return r; } }
        // The game was started before this party (or in another one): it plays without it, and finds no room here.
        string Mine { get { return Code + " " + Slot; } }
        public bool Apart { get { if (A.Look || !Ready || !A.Game.Up) return false; try { return File.ReadAllText(At("played.txt")).Trim() != Mine; } catch { return true; } } }

        // -- into one --
        public void Join(string code, string password)
        {
            string region; var a = new List<string> { "--join", code, "--name", Player(), "--game", Game(out region) };
            if (password != "") { a.Add("--password"); a.Add(password); }
            if (Hidden) a.Add("--hide-name");
            Start(a);
        }
        public void Create(string name, int slots, string password, string note, bool listed, bool cruise)
        {
            string region, game = Game(out region);
            if (name == "") name = Hidden ? T.Get("on.unnamed") : string.Format(T.Get("on.named"), S.Get("PS3_USER_NAME").Trim());
            var a = new List<string> { "--host", name, "--name", Player(), "--game", game, "--region", region, "--slots", slots.ToString(CultureInfo.InvariantCulture) };
            if (password != "") { a.Add("--password"); a.Add(password); }
            if (note != "") { a.Add("--note"); a.Add(note); }
            if (!listed) a.Add("--private");
            if (Hidden) a.Add("--hide-name");
            if (cruise) { a.Add("--kind"); a.Add("cruise"); }
            Start(a);
        }
        static string Quote(string s) { return "\"" + (s ?? "").Replace("\"", "").TrimEnd('\\') + "\""; }
        void Start(List<string> args)
        {
            if (A.Look || Alive || leaving) return;
            if (!File.Exists(LinkExe)) { Error = T.Get("on.nolink"); Changed(); return; }
            try
            {
                Directory.CreateDirectory(Dir);
                try { File.Delete(At("link_status.json")); } catch { }
                resumes = 0; hosting = args.Contains("--host"); Error = ""; Status = Starting();
                link = Launch(string.Join(" ", args.ConvertAll(delegate (string x) { return Quote(x); }).ToArray()));
                Watch();
            }
            catch (Exception e) { link = null; Status = null; Error = e.Message; }
            Changed();
        }
        static Dictionary<string, object> Starting() { return new Dictionary<string, object> { { "state", "starting" } }; }
        Process Launch(string args)
        {
            try { File.Delete(At("link.quit")); } catch { }
            string extra = Environment.GetEnvironmentVariable("GT5_LINK_ARGS");   // tests: a local lobby, --bind 127.0.0.1 --no-stun
            // GT5_LINK_RELAY (settings.bat): relay servers this player may use, "host:port[,host:port]"; none of its own when empty.
            string relay = (S.Get("GT5_LINK_RELAY") ?? "").Trim();
            string common = " --lobby " + Quote(Lobby) + " --session " + Quote(At("link_session.json")) + " --status " + Quote(At("link_status.json")) + " --log " + Quote(At("link.log")) +
                            " --quit-file " + Quote(At("link.quit")) + (relay == "" ? "" : " --relay " + Quote(relay)) + (string.IsNullOrEmpty(extra) ? "" : " " + extra);
            var pr = Process.Start(new ProcessStartInfo(LinkExe, args + common) { UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = Dir });
            try { File.WriteAllText(At("link.run"), pr.Id + " " + pr.StartTime.ToUniversalTime().Ticks.ToString(CultureInfo.InvariantCulture)); } catch { }
            return pr;
        }
        // The launcher opened: the link that is already running, or, when it isn't but the party's session is still there (the PC restarted or
        // slept), the link again: the same player number.
        public void Resume()
        {
            if (A.Look || link != null) return;
            try
            {
                string[] f = File.ReadAllText(At("link.run")).Split(new[] { ' ', '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries);
                var pr = Process.GetProcessById(int.Parse(f[0], CultureInfo.InvariantCulture));
                if (!pr.HasExited && pr.StartTime.ToUniversalTime().Ticks.ToString(CultureInfo.InvariantCulture) == f[1]) { link = pr; Watch(); Tick(); return; }
            }
            catch { }
            if (File.Exists(At("link_session.json"))) Back();
        }
        void Back()
        {
            if (resumes >= 3 || leaving || !File.Exists(LinkExe)) return;
            resumes++;
            try { Status = Starting(); link = Launch("--resume"); Watch(); } catch { link = null; Status = null; }
        }

        // -- while in it, and while the list is in sight --
        public void Watch()
        {
            if (A.Look) return;
            if (timer == null) { timer = new DispatcherTimer(DispatcherPriority.Background) { Interval = TimeSpan.FromSeconds(1) }; timer.Tick += delegate { Tick(); }; }
            if (!timer.IsEnabled) timer.Start();
        }
        void Tick()
        {
            if (link == null)
            {
                if (!Watched) { timer.Stop(); return; }
                if (!A.IsSmall() && (DateTime.UtcNow - asked).TotalSeconds >= 5) Ask();
                return;
            }
            Dictionary<string, object> st = null;
            try { st = ModTools.Json(File.ReadAllText(At("link_status.json"))); } catch { }
            if (st != null) Status = st;
            // Somebody new: said, and the taskbar's button lights up when the launcher is out of sight.
            if (Ready)
            {
                var now1 = new HashSet<string>(); foreach (var m in Members) if (Str(m, "state") != "you") now1.Add(Str(m, "name"));
                if (here != null) foreach (string x in now1) if (!here.Contains(x)) { A.Say(string.Format(T.Get("on.joined"), x)); Gt5Launcher.Outside.Light(A.Shell); break; }
                here = now1;
            }
            else here = null;
            // The answer to a removal: the list changes by itself, only a no is said.
            var kick = Sub(Status, "kick"); int n = Num(kick, "n", -1);
            if (kick != null && n != kicked) { if (!Yes(kick, "ok") && (kicked >= 0 || n > 0)) A.Say(Words(Str(kick, "error"))); kicked = n; }
            if (!Alive)
            {
                // It ended. Turned away, or the party closed: why, over the list. Stopped while in the party: back in.
                string state = Str(Status, "state"); link = null;
                if ((state == "running" || state == "starting") && !leaving && File.Exists(At("link_session.json"))) Back();
                else { Error = End(Status); Status = null; kicked = -1; try { File.Delete(At("link_status.json")); } catch { } asked = DateTime.MinValue; }
            }
            Slow();
            // The file is written every second: told only when something in it is another.
            string now = Status == null ? "" : new JavaScriptSerializer().Serialize(new object[] { Str(Status, "state"), Name, Code, Status.ContainsKey("members") ? Status["members"] : null, Sub(Status, "relay"), Sub(Status, "hostcheck"), Best });
            if (now != drawn) { drawn = now; Changed(); }
        }
        // Never "connecting" for ever: past 45 seconds it can't be reached (an older GT5Link never says so).
        void Slow()
        {
            var still = new HashSet<int>();
            foreach (var m in Members)
            {
                string s = Str(m, "state"); if (s != "connecting" && s != "reconnecting") continue;
                int slot = Num(m, "slot", 0); DateTime since; still.Add(slot);
                if (!waits.TryGetValue(slot, out since)) waits[slot] = since = DateTime.UtcNow;
                if ((DateTime.UtcNow - since).TotalSeconds > 45) m["state"] = "unreachable";
            }
            foreach (int k in new List<int>(waits.Keys)) if (!still.Contains(k)) waits.Remove(k);
        }

        public string NameOf(int slot) { foreach (var m in Members) if (Num(m, "slot", 0) == slot) return Str(m, "name"); return "#" + slot; }
        // Who would be the better host by GT5Link's rule (its pings, and everybody's upload once checked); 0: nobody.
        public int Best { get { var a = Sub(Status, "advice"); return Str(a, "suggestion") == "" ? 0 : Num(a, "best", 0); } }
        // How a member is reached: "" when directly.
        public string Way(Dictionary<string, object> m)
        {
            string s = Str(m, "state"); int via = Num(m, "via", 0);
            if (s == "you") return "";
            if (s == "direct" || s == "relayed") return Str(m, "route") == "lobby" || Str(m, "route") == "server" ? T.Get("on.relay") : via > 0 ? string.Format(T.Get("on.via"), NameOf(via)) : "";
            if (s != "unreachable") return T.Get("on.connecting");
            // The lobby's relay said no: until when.
            var relay = Sub(Status, "relay"); string why = Str(relay, "state") == "refused" ? Str(relay, "reason") : "";
            if (why == "party" || why == "address" || why == "day") return string.Format(T.Get("on.relay.until"), DateTime.UtcNow.Date.AddDays(1).ToLocalTime().ToString("t", CultureInfo.CurrentCulture));
            return T.Get("on.unreach");
        }
        public void Kick(int slot)
        {
            if (slot <= 0 || !CanKick) return;
            try { File.WriteAllText(At("link_session.kick"), slot.ToString(CultureInfo.InvariantCulture)); } catch (Exception e) { A.Say(e.Message); }
        }
        // Everybody's upload is measured, about four seconds each; seconds left, -1: it isn't running, -2: this GT5Link has none.
        public int Checking { get { var h = Sub(Status, "hostcheck"); return h == null ? -2 : Str(h, "state") == "running" ? Math.Max(0, Num(h, "left_s", 0)) : -1; } }
        public void CheckHost() { if (Checking == -1) try { File.WriteAllText(At("link_session.hostcheck"), "check"); } catch (Exception e) { A.Say(e.Message); } }

        public string Invite() { return string.Format("Join my GT5 Recomp party \"{0}\": code {1} (launcher > Online, or {2})", Name, Code, Lobby); }

        public void Leave()
        {
            if (leaving || A.Look) return;
            leaving = true;
            try { File.WriteAllText(At("link.quit"), "quit"); } catch { }
            var pr = link;
            ThreadPool.QueueUserWorkItem(delegate
            {
                bool ended = true;
                try { ended = pr == null || pr.WaitForExit(8000); } catch { }
                if (!ended) try { pr.Kill(); } catch { }        // only the link this launcher started or found, by its process
                try { File.Delete(At("link_session.json")); } catch { }
                try { File.Delete(At("link_status.json")); } catch { }
                A.Later(delegate { leaving = false; link = null; Status = null; Error = ""; drawn = ""; asked = DateTime.MinValue; Changed(); });
            });
        }

        // -- why, in the player's language --
        string End(Dictionary<string, object> st)
        {
            string state = Str(st, "state");
            if (state == "gone")
                switch (Str(st, "reason"))
                {
                    case "kicked": case "removed": return T.Get("on.no.kicked");
                    case "expired": return T.Get("on.expired");
                    default: return T.Get("on.closed");
                }
            if (state == "unreachable") return T.Get("on.offline");
            if (state == "refused" || state == "error") return Words(Str(st, "error"));
            return "";
        }
        // The lobby's English answers (lobby\src\worker.js); another one as it is.
        public static string Words(string err)
        {
            switch (err)
            {
                case "This address can't open parties.": case "This address can't join parties.": return T.Get("on.no.ban");
                case "too many parties from one address": return T.Get("on.no.three");
                case "Too many new parties from this address in the last hour. Try again later.": case "the lobby is full, try again later": return T.Get("on.no.later");
                case "Too many tries to join from this address. Wait a few minutes and try again.":
                case "Too many wrong passwords for this party. Wait a few minutes and try again.":
                case "Too many wrong passwords from this address. Wait a few minutes and try again.": return T.Get("on.no.minutes");
                case "The host took you out of this party.": return T.Get("on.no.kicked");
                case "Too many players from this address are in parties already.": return T.Get("on.no.seats");
                case "wrong party password": return T.Get("on.no.pw");
                case "no open party with that code": return T.Get("on.no.code");
                case "the party is full": return T.Get("on.no.full");
            }
            return string.IsNullOrEmpty(err) ? T.Get("e.oops") : err;
        }

        // play.bat for this party: the same file with HERE set to the GT5 folder (it runs from .gt5\party) and the party's LAN values after the
        // settings.bat line. Null when play.bat doesn't have those lines.
        public string Bat()
        {
            try
            {
                string addr = Str(Status, "address"); int slot = Slot, dot = addr.LastIndexOf('.');
                if (slot <= 0 || dot <= 0) return null;
                var peers = new List<string>();
                for (int i = 1; i <= 16; i++) peers.Add(addr.Substring(0, dot) + "." + i);
                var enc = Encoding.GetEncoding(CultureInfo.CurrentCulture.TextInfo.OEMCodePage);          // as cmd reads a .bat
                var lines = Lines(new List<string>(File.ReadAllLines(P.PlayBat, enc)), Path.GetFileName(P.Gt5.TrimEnd('\\')), addr, peers, Lan.Id(Player(), slot.ToString(CultureInfo.InvariantCulture)), slot);
                if (lines == null) return null;
                Directory.CreateDirectory(Dir); string path = At("play-party.bat");
                File.WriteAllLines(path, lines.ToArray(), enc);
                File.WriteAllText(At("played.txt"), Mine);
                return path;
            }
            catch { return null; }
        }
        public static List<string> Lines(List<string> l, string gt5, string addr, List<string> peers, string id, int slot)
        {
            int here = l.FindIndex(delegate (string x) { return x.TrimStart().StartsWith("set \"HERE=", StringComparison.OrdinalIgnoreCase); });
            int call = l.FindIndex(delegate (string x) { return !x.TrimStart().StartsWith("REM", StringComparison.OrdinalIgnoreCase) && x.IndexOf("call ", StringComparison.OrdinalIgnoreCase) >= 0 && x.IndexOf("settings.bat\"", StringComparison.OrdinalIgnoreCase) >= 0; });
            if (here < 0 || call < 0) return null;
            l[here] = "for %%I in (\"%~dp0..\\..\\" + gt5.Replace("%", "%%") + "\\.\") do set \"HERE=%%~fI\\\"";
            l.InsertRange(call + 1, new[] {
                "REM Online party: this PC is player " + slot + ", and GT5Link.exe carries the LAN play.",
                "set \"GT5_LAN=1\"", "set \"GT5_LAN_IP=" + addr + "\"", "set \"GT5_LAN_PEERS=" + string.Join(",", peers.ToArray()) + "\"", "set \"GT5_LAN_ID=" + id + "\"", "set \"GT5_LAN_PASSWORD=\"" });
            return l;
        }
    }
}
