// GT5 Course Maker: the track in the running game. The editor leaves the road in GT5\coursemaker\live\ and says what it wants; the
// game builds it, drives on it and writes back where its car is. Files are written beside and renamed, so neither reads half of one.
//   editor.txt  alive=<unix seconds>, once a second          track.pwy  the road (PwyFormat.Payload)
//   want.txt    seq, do=show, at (metres from row 0, -1: the car stays), view=car|keep
//   game.txt    alive, seq (last one done), state, why, mine (one of the player's own tracks), shown (the road is one sent here), x y z speed along
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;
using System.Windows.Threading;

namespace Gt5CourseMaker
{
    // The files alone, without a window (the checks use it too).
    class LiveFolder
    {
        public readonly string Dir; public int Seq; static readonly CultureInfo C = CultureInfo.InvariantCulture;
        public LiveFolder(string gt5) { Dir = Path.Combine(gt5, "coursemaker", "live"); }
        public static long Unix() { return (long)(DateTime.UtcNow - new DateTime(1970, 1, 1)).TotalSeconds; }
        public static void Put(string file, byte[] b)
        {
            string t = file + ".tmp"; File.WriteAllBytes(t, b); for (int i = 0; ; i++) try { if (File.Exists(file)) File.Replace(t, file, null); else File.Move(t, file); return; } catch (IOException) { if (i > 20) throw; Thread.Sleep(5); } catch (UnauthorizedAccessException) { if (i > 20) throw; Thread.Sleep(5); }
        }
        public static void Text(string file, string s) { Put(file, new UTF8Encoding(false).GetBytes(s)); }
        // What an earlier time left is taken away before the game is told that the editor is there: whatever it finds after that is meant.
        public void Begin() { foreach (string n in new[] { "want.txt", "game.txt" }) Seq = Math.Max(Seq, (int)Num(Read(n), "seq", 0)); try { File.Delete(Path.Combine(Dir, "want.txt")); } catch (IOException) { } catch (UnauthorizedAccessException) { } }
        public void Alive() { Directory.CreateDirectory(Dir); Text(Path.Combine(Dir, "editor.txt"), "alive=" + Unix() + "\n"); }
        public void Gone() { try { File.Delete(Path.Combine(Dir, "editor.txt")); } catch { } }
        public void Send(byte[] road, double at, string view)
        {
            Directory.CreateDirectory(Dir); int next = Seq + 1;
            Put(Path.Combine(Dir, "track.pwy"), road); Text(Path.Combine(Dir, "want.txt"), "seq=" + next + "\ndo=show\nat=" + at.ToString("0.0", C) + "\nview=" + view + "\n"); Seq = next;                       // (one that couldn't be written is tried again)
        }
        public Dictionary<string, string> Read(string name)
        {
            try
            {
                string f = Path.Combine(Dir, name); if (!File.Exists(f)) return null; string s; using (var fs = new FileStream(f, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) using (var r = new StreamReader(fs, Encoding.UTF8)) s = r.ReadToEnd();
                var d = new Dictionary<string, string>(); foreach (var part in s.Split('\n', ' ')) { int i = part.IndexOf('='); if (i > 0) d[part.Substring(0, i).Trim()] = part.Substring(i + 1).Trim(); } return d;
            }
            catch { return null; }
        }
        public static double Num(Dictionary<string, string> d, string k, double none) { string s; double v; return d != null && d.TryGetValue(k, out s) && double.TryParse(s, NumberStyles.Float, C, out v) ? v : none; }
        public static string Str(Dictionary<string, string> d, string k) { string s; return d != null && d.TryGetValue(k, out s) ? s : ""; }
    }

    class Live
    {
        readonly Shell sh; readonly DispatcherTimer timer = new DispatcherTimer(); LiveFolder folder; public bool On; public Func<bool> Running = GameStore.GameRunning; public Func<bool> Launch;      // Launch: tests put their own game here
        DateTime lastAlive, changed, started; bool dirty, first, told; long ticks; double[] carWas, carNow; DateTime carAt; double heading, to = -1; bool there, own;
        public Live(Shell s) { sh = s; Launch = Start; timer.Interval = TimeSpan.FromMilliseconds(50); timer.Tick += delegate { Tick(); }; if (!Program.Pictures) timer.Start(); sh.D.Changed += delegate(bool drag) { if (!drag) { dirty = true; changed = DateTime.Now; } }; sh.D.Loaded += delegate { dirty = true; first = true; changed = DateTime.Now; }; }
        public bool There { get { return there; } }                  // the game shows this track

        public void Press()
        {
            if (On) { Stop(); return; } if (GameStore.Gt5Dir == null) { sh.Say(S.Get("live.nogame")); return; } if (!sh.D.Has) return; folder = new LiveFolder(GameStore.Gt5Dir); On = true; first = true; dirty = true; told = false; to = -1; own = true; changed = DateTime.MinValue; started = DateTime.Now; sh.Ed.LiveText(S.Get("live.stop"));
            ownOf = 0; try { folder.Begin(); folder.Alive(); } catch (IOException) { Stop(); sh.Say(S.Get("live.failed")); return; } catch (UnauthorizedAccessException) { Stop(); sh.Say(S.Get("live.failed")); return; }
            Owns(); lastAlive = DateTime.Now; if (Hears()) { sh.Ed.Game(S.Get("live.sending"), false); return; }
            if (Running()) { sh.Ed.Game(S.Get("live.waiting"), false); return; } if (Launch()) sh.Ed.Game(S.Get("live.starting"), false); else { Stop(); sh.Say(S.Get("live.nostart")); }
        }
        public void Stop() { if (!On) return; On = false; there = false; carWas = carNow = null; if (folder != null) folder.Gone(); sh.Ed.LiveText(S.Get("ed.live")); sh.Ed.Game(null, false); sh.Ed.CarAt(null, null); }
        public void Close() { if (On) Stop(); timer.Stop(); }
        // The car goes to that place of the lap.
        public void DriveFrom(double s) { if (!On || !sh.D.Has) return; to = s / sh.D.L.Length * sh.D.R.Length; dirty = true; changed = DateTime.MinValue; }
        void Send(double at, string view) { var p = sh.D.P.Clone(); p.Road = RoadEdit.ForSave(p.Road, p); try { RoadEdit.Require(p.Road); } catch (InvalidOperationException e) { dirty = false; sh.Ed.Game(e.Message, false); return; } folder.Send(PwyFormat.Payload(p), at, view); dirty = first = false; to = -1; }
        bool Hears() { var g = folder.Read("game.txt"); return g != null && Math.Abs(LiveFolder.Unix() - LiveFolder.Num(g, "alive", 0)) < 5; }

        void Tick()
        {
            if (!On) return; ticks++; try
            {
                if (sh.D.Has) Owns();
                if ((DateTime.Now - lastAlive).TotalMilliseconds > 900) { folder.Alive(); lastAlive = DateTime.Now; }
                if (dirty && sh.D.Has && !sh.D.Dragging && (DateTime.Now - changed).TotalMilliseconds > 350) Send(to >= 0 ? to : first ? Math.Max(0, sh.D.R.StartDistance - 25) : -1, first || to >= 0 ? "car" : "keep");
                if (ticks % 3 == 0) Listen(); Dot();
            }
            catch (IOException) { } catch (UnauthorizedAccessException) { } catch (Exception) { dirty = false; sh.Ed.Game(S.Get("live.failed"), false); }
        }
        void Listen()
        {
            var g = folder.Read("game.txt"); if (g == null || Math.Abs(LiveFolder.Unix() - LiveFolder.Num(g, "alive", 0)) >= 5)
            {
                if (there) { there = false; carWas = carNow = null; sh.Ed.CarAt(null, null); } double wait = (DateTime.Now - started).TotalSeconds; bool run = Running(); if (run) { sh.Ed.Game(S.Get("live.waiting"), false); told = true; } else if (told || wait > 60) { Stop(); sh.Say(S.Get("live.ended")); } return;
            }
            told = true; int seq = (int)LiveFolder.Num(g, "seq", 0); string state = LiveFolder.Str(g, "state"), why = LiveFolder.Str(g, "why"); there = LiveFolder.Str(g, "mine") == "1" && LiveFolder.Str(g, "shown") == "1";
            if (state == "failed" && seq >= folder.Seq) sh.Ed.Game(Why(why), false); else if (seq < folder.Seq || state == "busy" || state == "loading" || state == "paused") sh.Ed.Game(state == "menu" ? Go() : S.Get(state == "paused" ? "live.paused" : "live.building"), false); else if (there) sh.Ed.Game(S.Get("live.there"), true); else sh.Ed.Game(Go(), false);
            double x = LiveFolder.Num(g, "x", double.NaN), y = LiveFolder.Num(g, "y", 0), z = LiveFolder.Num(g, "z", double.NaN); if (!there || double.IsNaN(x + z)) { if (carNow != null) { carNow = carWas = null; sh.Ed.CarAt(null, null); } return; }
            if (carNow == null) { carNow = carWas = new[] { x, y, z }; heading = Road(x, z); } else if (carNow[0] != x || carNow[2] != z) { double dx = x - carNow[0], dz = z - carNow[2], d = Math.Sqrt(dx * dx + dz * dz); carWas = d > 80 ? new[] { x, y, z } : Between(); if (d > 0.25 && d <= 80) heading = Math.Atan2(dz, dx) * 180 / Math.PI; else if (d > 80) heading = Road(x, z); carNow = new[] { x, y, z }; carAt = DateTime.Now; }
        }
        // Which way the road goes there: for a car that stands.
        double Road(double x, double z) { double off, a, b, tx, ty, k; if (sh.D.L == null) return 0; sh.D.L.At(sh.D.L.Nearest(x, -z, out off), out a, out b, out tx, out ty, out k); return Math.Atan2(-ty, tx) * 180 / Math.PI; }
        double[] Between() { double f = Math.Min(1, (DateTime.Now - carAt).TotalSeconds / 0.21); return new[] { carWas[0] + (carNow[0] - carWas[0]) * f, carWas[1] + (carNow[1] - carWas[1]) * f, carWas[2] + (carNow[2] - carWas[2]) * f }; }
        void Dot() { if (carNow == null) return; var p = Between(); sh.Ed.CarAt(new[] { p[0], -p[2], -heading }, new[] { p[0], p[1], p[2], heading }); }
        // The road goes into a race on one of the player's own tracks in the same scenery: without one there, this track is saved first.
        public string Go() { return own ? string.Format(S.Get("live.scenery"), sh.D.T.Name) : S.Get("live.first"); }
        // Is there one of the player's tracks in this scenery? Looked up beside the window, for each scenery once.
        ulong ownOf;
        void Owns()
        {
            ulong code = sh.D.R.TemplateCode; if (code == ownOf) return; ownOf = code; if (Program.Pictures) { own = Own(code); return; }
            new Thread(delegate() { bool yes = Own(code); sh.Dispatcher.BeginInvoke(new Action(delegate { if (code == ownOf) own = yes; })); }) { IsBackground = true }.Start();
        }
        static bool Own(ulong code) { try { foreach (var f in GameStore.Folders()) foreach (var t in GameStore.Tracks(f)) try { if (PwyFormat.Read(t.Pwy).Road.TemplateCode == code) return true; } catch { } } catch { } return false; }
        string Why(string why)
        {
            switch (why) { case "scenery": case "no_track": case "not_yours": return Go(); case "replay": return S.Get("live.replay"); case "online": return S.Get("live.online"); case "split": return S.Get("live.split"); case "release": return S.Get("live.release"); }
            return S.Get("live.failed");
        }

        // The game, started the way the launcher starts it.
        bool Start()
        {
            string bat = Path.Combine(GameStore.Gt5Dir, "play.bat"); if (!File.Exists(bat)) return false; try
            {
                var psi = new ProcessStartInfo("cmd.exe", "/c \"\"" + bat + "\"\"") { WorkingDirectory = GameStore.Gt5Dir, UseShellExecute = false, CreateNoWindow = true, WindowStyle = ProcessWindowStyle.Hidden }; var me = Process.GetCurrentProcess(); long good = GoodProcessors(); IntPtr was = me.ProcessorAffinity;
                try { if (good != 0) me.ProcessorAffinity = new IntPtr(good); } catch { } try { Process.Start(psi).Dispose(); } finally { try { me.ProcessorAffinity = was; } catch { } } return true;
            }
            catch { return false; }
        }
        // Processors the launcher's check found to miscompute (.gt5\pc-check.json) are kept from the game. 0: all are fine.
        static long GoodProcessors()
        {
            try
            {
                string f = Path.Combine(Path.GetDirectoryName(GameStore.Gt5Dir), ".gt5", "pc-check.json"); if (!File.Exists(f)) return 0; var d = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(File.ReadAllText(f)); object o; int n = Environment.ProcessorCount; if (n > 64 || !d.TryGetValue("logical", out o) || Convert.ToInt32(o, CultureInfo.InvariantCulture) != n) return 0; if (!d.TryGetValue("bad", out o) || o == null) return 0;
                var bad = new List<int>(); var arr = o as System.Collections.IEnumerable; if (arr != null && !(o is string)) foreach (var x in arr) bad.Add(Convert.ToInt32(x, CultureInfo.InvariantCulture)); else bad.Add(Convert.ToInt32(o, CultureInfo.InvariantCulture)); long mask = 0; int left = 0; for (int i = 0; i < n; i++) if (!bad.Contains(i)) { mask |= 1L << i; left++; } return bad.Count == 0 || left < 2 ? 0 : mask;
            }
            catch { return 0; }
        }
    }
}
