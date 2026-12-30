// Mods > Create: a race of one's own, the old Seasonal Events, and the Course Maker's tracks. The scripts race_maker.py, seasonal.py and
// course_tracks.py check and write everything; a race is the JSON they read (a .gt5race file).
using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    // Reading the scripts' answers.
    static class Js
    {
        public static int Int(Dictionary<string, object> d, string k, int def)
        {
            object o;
            if (d == null || !d.TryGetValue(k, out o) || o == null || o is bool) return def;
            try { return Convert.ToInt32(o, CultureInfo.InvariantCulture); } catch { return def; }
        }
        public static List<string> Strings(Dictionary<string, object> d, string k)
        {
            var l = new List<string>(); object o;
            if (d != null && d.TryGetValue(k, out o) && o is IEnumerable && !(o is string)) foreach (object x in (IEnumerable)o) if (x != null) l.Add(Convert.ToString(x, CultureInfo.InvariantCulture));
            return l;
        }
        public static Dictionary<string, object> Sub(Dictionary<string, object> d, string k) { object o; return d != null && d.TryGetValue(k, out o) ? o as Dictionary<string, object> : null; }
        public static string Lap(int ms) { return ms <= 0 ? "" : string.Format(CultureInfo.InvariantCulture, "{0}:{1:00.000}", ms / 60000, (ms % 60000) / 1000.0); }
        public static string Money(int n) { return n.ToString("N0", CultureInfo.CurrentCulture) + " Cr."; }
        // The words for what went wrong: the launcher's own when it has them, else the script's sentence.
        public static string Why(Dictionary<string, object> r, string o, string e)
        {
            string why = ModTools.Str(r, "why"), text = ModTools.Str(r, "text");
            if (why == "game") return T.Get("fail.game");
            if (why == "nosave") return T.Get("sv.none");
            if (why == "places") return T.Get("sea.places");
            return text != "" ? text : ModTools.LastLine(o, e);
        }
        // One script at a time, its answer when it is one that says ok. no: another answer that is dealt with (true).
        public static void Ask(Hub A, string script, List<string> args, Action<Dictionary<string, object>> ok, Func<Dictionary<string, object>, bool> no)
        {
            string file = A.Script(script);
            if (A.Look) return;
            if (!ModTools.Ready(A.P, file)) { A.Say(T.Get("t.missing")); return; }
            args.Insert(0, file); args.Add("--json");
            ModTools.Run(null, A.P, args, delegate (int code, string o, string e)
            {
                var r = ModTools.Json(o);
                if (code == 0 && r != null && (ModTools.True(r, "ok") || !r.ContainsKey("ok"))) { ok(r); return; }
                if (no != null && r != null && no(r)) return;
                A.Say(Why(r, o, e));
            });
        }
    }

    // The race itself, without a window.
    class RaceDoc
    {
        public const int Most = 6;
        public string Name = "", Author = "", Note = "", Grid = "back";
        public int Count = 12, Skill = 100;
        public List<Dictionary<string, object>> Races = new List<Dictionary<string, object>>();
        public List<string> Cars = new List<string>();
        // What there is no line for stays as it came.
        public Dictionary<string, object> Rules = new Dictionary<string, object>(), Options = new Dictionary<string, object>();

        public static Dictionary<string, object> NewRace(string track)
        {
            return new Dictionary<string, object> { { "track", track }, { "reverse", false }, { "laps", 5 }, { "weather", "dry" }, { "time", "12:00" }, { "start", "grid" }, { "prize", new List<int> { 50000 } } };
        }
        // As race_maker.py answers it: what is missing has its usual value.
        public static RaceDoc From(Dictionary<string, object> d)
        {
            var x = new RaceDoc { Name = ModTools.Str(d, "name"), Author = ModTools.Str(d, "author"), Note = ModTools.Str(d, "note") };
            foreach (var r in ModTools.Rows(d, "races")) x.Races.Add(new Dictionary<string, object>(r));
            var f = Js.Sub(d, "field");
            x.Cars = Js.Strings(f, "cars"); x.Count = Js.Int(f, "count", 12); x.Skill = Js.Int(f, "skill", 100);
            if (ModTools.Str(f, "grid") != "") x.Grid = ModTools.Str(f, "grid");
            x.Rules = Js.Sub(d, "rules") ?? x.Rules; x.Options = Js.Sub(d, "options") ?? x.Options;
            return x;
        }
        public Dictionary<string, object> Out()
        {
            return new Dictionary<string, object> {
                { "format", "gt5-race" }, { "version", 1 }, { "name", Name.Trim() }, { "author", Author }, { "note", Note }, { "races", Races },
                { "field", new Dictionary<string, object> { { "cars", Cars }, { "count", Count }, { "skill", Skill }, { "grid", Grid } } }, { "rules", Rules }, { "options", Options } };
        }
        // The 16 strongest cars under a power limit, with that drive: the ones nearest the limit make a race.
        public static List<string> ByPower(List<Car> cars, int most, string drive)
        {
            var l = cars.FindAll(delegate (Car c) { return c.Ps > 0 && (most <= 0 || c.Ps <= most) && (drive == "" || c.Drive == drive); });
            l.Sort(delegate (Car a, Car b) { return b.Ps != a.Ps ? b.Ps.CompareTo(a.Ps) : string.CompareOrdinal(a.Label, b.Label); });
            var r = new List<string>(); for (int i = 0; i < l.Count && i < 16; i++) r.Add(l[i].Label);
            return r;
        }
    }

    class RaceMaker
    {
        static readonly string[] Tyres = { "", "comfort_hard", "comfort_medium", "comfort_soft", "sports_hard", "sports_medium", "sports_soft", "sports_super_soft", "racing_hard", "racing_medium", "racing_soft", "racing_super_soft" };
        static readonly string[] TyreNames = { "", "Comfort Hard", "Comfort Medium", "Comfort Soft", "Sports Hard", "Sports Medium", "Sports Soft", "Sports Super Soft", "Racing Hard", "Racing Medium", "Racing Soft", "Racing Super Soft" };
        static readonly int[] Prizes = { 10000, 25000, 50000, 100000, 250000, 500000, 1000000, 2000000, 5000000 };
        readonly Shell s; readonly Hub A;
        RaceDoc doc; List<Dictionary<string, object>> tracks = new List<Dictionary<string, object>>(), places = new List<Dictionary<string, object>>();
        bool master; int place = -1; string mine = "";          // mine: the race this window put in; put in again it is no question
        Side side; Layer layer; StackPanel ends;

        public static void Open(Shell s) { new RaceMaker(s).Show(null); }
        // A race mod that is there, to be changed: its mod.json has the race.
        public static bool Edit(Shell s, ModInfo m)
        {
            try
            {
                var d = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(File.ReadAllText(Path.Combine(m.Dir, "mod.json")));
                var c = Js.Sub(d, "custom_race"); var r = Js.Sub(c, "race"); if (r == null) return false;
                var w = new RaceMaker(s) { place = Js.Int(c, "place", -1), mine = ModTools.Str(r, "name") }; w.Show(RaceDoc.From(r)); return true;
            }
            catch { return false; }
        }
        RaceMaker(Shell s) { this.s = s; A = s.A; }

        void Show(RaceDoc d)
        {
            doc = d; A.Cars.Want();
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_RACES_FILE");      // the answers of "tracks" and "places" in one, for pictures and tests
            if (!string.IsNullOrEmpty(test)) { var r = ModTools.Json(File.ReadAllText(test)); tracks = ModTools.Rows(r, "tracks"); places = ModTools.Rows(r, "places"); master = ModTools.True(r, "master_mod"); }
            var box = new DockPanel();
            var line = new DockPanel { Margin = new Thickness(0, 14, 0, 0), LastChildFill = false }; DockPanel.SetDock(line, Dock.Bottom);
            line.Children.Add(new IconBtn(Ui.Dots, T.Get("more"), 38, null) { Margin = new Thickness(-6, 0, 0, 0) });
            var dots = (IconBtn)line.Children[0]; dots.Click += delegate { s.OpenMenu(Ui.Where(dots, s), 240, Menu()); };
            ends = new StackPanel { Orientation = Orientation.Horizontal }; DockPanel.SetDock(ends, Dock.Right); line.Children.Add(ends);
            box.Children.Add(line);
            side = new Side(196, new Thickness(-14, 0, 28, 0), new Thickness(0, -6, 0, 0)); box.Children.Add(side);
            side.Fill = Fill;
            layer = s.Sheet2(T.Get("rm.title"), box, 1000, 644, delegate { layer = null; });
            if (tracks.Count > 0) { Ready(); return; }
            Js.Ask(A, "race_maker.py", new List<string> { "tracks" }, delegate (Dictionary<string, object> r)
            {
                tracks = ModTools.Rows(r, "tracks");
                Js.Ask(A, "race_maker.py", new List<string> { "places" }, delegate (Dictionary<string, object> q) { places = ModTools.Rows(q, "places"); master = ModTools.True(q, "master_mod"); Ready(); }, null);
            }, null);
        }
        void Ready()
        {
            if (layer == null || tracks.Count == 0) return;
            if (doc == null) { doc = new RaceDoc { Name = T.Get("rm.first") }; doc.Races.Add(RaceDoc.NewRace(ModTools.Str(tracks[0], "label"))); }
            if (doc.Races.Count == 0) doc.Races.Add(RaceDoc.NewRace(ModTools.Str(tracks[0], "label")));
            ends.Children.Clear();
            if (master) ends.Children.Add(new Btn(T.Get("rm.mygame"), Look2.Plain, MyGame) { Height = 38, Margin = new Thickness(0, 0, 10, 0) });
            ends.Children.Add(new Btn(T.Get("rm.install"), Look2.Main, delegate { Install(doc.Name.Trim() == mine && mine != ""); }) { Height = 38 });
            Parts("event");
        }
        void Parts(string at)
        {
            side.Clear(); side.Part("event", T.Get("rm.event"));
            for (int i = 0; i < doc.Races.Count; i++) side.Part("r" + i, doc.Races.Count == 1 ? T.Get("rm.race") : T.Get("rm.race") + " " + (i + 1));
            if (doc.Races.Count < RaceDoc.Most) side.AtLeft(new Btn(T.Get("rm.add"), Look2.Text, delegate { var last = doc.Races[doc.Races.Count - 1]; doc.Races.Add(new Dictionary<string, object>(last)); Parts("r" + (doc.Races.Count - 1)); }) { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(6, 8, 0, 0) });
            side.Open(at); s.Settle(); s.Put(side.First(), s.ByKeys);
        }
        Dictionary<string, object> TrackOf(string label) { return tracks.Find(delegate (Dictionary<string, object> t) { return ModTools.Str(t, "label") == label; }); }
        string TrackName(string label) { var t = TrackOf(label); return t != null ? ModTools.Str(t, "name") : label; }

        void Fill(string id) { if (id == "event") Event(); else Race(int.Parse(id.Substring(1), CultureInfo.InvariantCulture)); }
        static Value Choice(string[] names, int at, Action<int> pick)
        {
            if (Segments.Fit(names)) { var g = new Segments(names, at); g.Changed += pick; return g; }
            var d = new Drop(names, at, ""); d.Changed += pick; return d;
        }
        static string[] Names(string pre, string[] vals) { var l = new string[vals.Length]; for (int i = 0; i < l.Length; i++) l[i] = vals[i] == "" ? T.Get("rm.any") : pre == "" ? vals[i] : T.Get(pre + vals[i]); return l; }

        void Event()
        {
            var name = new Field(doc.Name, T.Get("rm.name"), 40); name.Typed += delegate (string v) { doc.Name = v; }; side.Add("name", T.Get("rm.name"), null, new FieldValue(name, Ui.Col));
            var fit = Fits(); var words = new List<string>(); foreach (var p in fit) words.Add(PlaceName(p));
            int at = fit.FindIndex(delegate (Dictionary<string, object> p) { return Js.Int(p, "place", 0) == place; });
            if (at < 0 && fit.Count > 0) { at = 0; place = Js.Int(fit[0], "place", 0); }
            var pl = new Drop(words.ToArray(), at, ""); pl.Changed += delegate (int i) { place = Js.Int(fit[i], "place", 0); }; side.Add("place", T.Get("rm.place"), null, pl);
            int most = 16; foreach (var r in doc.Races) most = Math.Min(most, Math.Max(2, Js.Int(TrackOf(ModTools.Str(r, "track")), "grid", 12)));
            doc.Count = Math.Max(2, Math.Min(most, doc.Count));
            var n = new Slide(2, most, 1, doc.Count, delegate (double v) { return v.ToString("0"); }); n.Changed += delegate (double v) { doc.Count = (int)v; }; side.Add("count", T.Get("rm.count"), null, n);
            string[] grid = { "back", "middle", "front" }; side.Add("grid", T.Get("rm.grid"), null, Choice(Names("rm.g.", grid), Array.IndexOf(grid, doc.Grid), delegate (int i) { doc.Grid = grid[i]; }));
            side.Add("cars", T.Get("rm.cars"), null, new Goes(PickCars, doc.Cars.Count == 0 ? T.Get("rm.none") : doc.Cars.Count == 1 ? A.Cars.Name(doc.Cars[0]) : string.Format(T.Get("rm.ncars"), doc.Cars.Count)));
            Limit("power", "max_power", "rm.maxpower", 2000); if (A.Version.Now != "01.00") Limit("pp", "max_pp", "rm.maxpp", 1000);
            var tn = (string[])TyreNames.Clone(); tn[0] = T.Get("rm.any"); var ty = new Drop(tn, Math.Max(0, Array.IndexOf(Tyres, ModTools.Str(doc.Rules, "tyres"))), ""); ty.Changed += delegate (int i) { doc.Rules["tyres"] = Tyres[i]; }; side.Add("tyres", T.Get("rm.tyres"), null, ty);
            string[] dr = { "", "FR", "FF", "4WD", "MR" }; side.Add("drive", T.Get("rm.drive"), null, Choice(Names("", dr), Math.Max(0, Array.IndexOf(dr, ModTools.Str(doc.Rules, "drive"))), delegate (int i) { doc.Rules["drive"] = dr[i]; }));
        }
        void Limit(string id, string rule, string name, int most)
        {
            int now = Js.Int(doc.Rules, rule, 0);
            side.Add(id, T.Get(name), null, RowList.Typed(now > 0 ? now.ToString(CultureInfo.InvariantCulture) : "", T.Get("rm.any"), 5, delegate (string v)
            {
                int i = 0; if (v.Trim() != "" && (!int.TryParse(v.Trim(), NumberStyles.None, CultureInfo.InvariantCulture, out i) || i > most)) return false;
                doc.Rules[rule] = i; return true;
            }));
        }
        // The events a race of this many rounds can stand in for.
        List<Dictionary<string, object>> Fits() { return places.FindAll(delegate (Dictionary<string, object> p) { return Js.Int(p, "races", 0) == doc.Races.Count; }); }
        string PlaceName(Dictionary<string, object> p)
        {
            var l = new List<string>(); foreach (string t in Js.Strings(p, "tracks")) l.Add(TrackName(t.StartsWith("r_") ? t.Substring(2) : t));
            string taken = ModTools.Str(p, "taken_by");
            return string.Format(T.Get("rm.level"), Js.Int(p, "level", 0)) + ", " + string.Join(", ", l.ToArray()) + (taken != "" ? " (" + taken + ")" : "");
        }
        void PickCars()
        {
            string title = T.Get("rm.cars"); A.Cars.Want();
            if (A.Cars.List().Count == 0) { s.Sheet2(title, A.Cars.None(s), 960, 600, null); return; }
            Table t = null;
            Action fill = delegate
            {
                var l = new List<Line>(); var rest = new List<Line>();
                foreach (var c in A.Cars.List()) { var x = Cars.LineOf(c); x.Tick = doc.Cars.Contains(c.Label); if (c.Ps > 0) x.Right = c.Ps.ToString("0") + " PS" + (c.Drive != "" ? "  ·  " + c.Drive : ""); (x.Tick.Value ? l : rest).Add(x); }
                l.AddRange(rest); t.List.Set(l);
            };
            var by = new Btn(T.Get("rm.pick"), Look2.Plain, delegate
            {
                var l = RaceDoc.ByPower(A.Cars.List(), Js.Int(doc.Rules, "max_power", 0), ModTools.Str(doc.Rules, "drive"));
                if (l.Count == 0) A.Say(T.Get("rm.nopick")); else { doc.Cars = l; fill(); }
            }) { Height = 38, Margin = new Thickness(12, 0, 0, 0) };
            t = new Table(by); fill(); A.Cars.Changed += fill;
            t.List.Pick += delegate (Line x)
            {
                if (!doc.Cars.Remove(x.Id)) { if (doc.Cars.Count >= 32) return; doc.Cars.Add(x.Id); }
                x.Tick = doc.Cars.Contains(x.Id); t.List.Again();
            };
            s.Sheet2(title, t, 960, 600, delegate { A.Cars.Changed -= fill; side.Again(); });
        }

        void Race(int k)
        {
            var r = doc.Races[k]; var t = TrackOf(ModTools.Str(r, "track"));
            var names = new List<string>(); foreach (var x in tracks) names.Add(ModTools.Str(x, "name"));
            var d = new Drop(names.ToArray(), t == null ? -1 : tracks.IndexOf(t), ModTools.Str(r, "track")); d.Changed += delegate (int i)
            {
                var n = tracks[i]; r["track"] = ModTools.Str(n, "label");
                if (!ModTools.True(n, "reverse")) r["reverse"] = false; if (!ModTools.True(n, "rain")) r["weather"] = "dry"; if (!ModTools.True(n, "night")) r["time"] = "12:00";
                A.Later(side.Again);
            };
            side.Add("track", T.Get("rm.track"), null, d);
            if (ModTools.True(t, "reverse")) { var v = new OnOff(ModTools.True(r, "reverse"), T.Get("on"), T.Get("off")); v.S.Changed += delegate (bool on) { r["reverse"] = on; }; side.Add("reverse", T.Get("rm.reverse"), null, v); }
            int laps = Js.Int(r, "laps", 0), mins = Js.Int(r, "minutes", 0);
            if (laps <= 0 && mins > 0) side.Add("laps", T.Get("rm.laps"), null, new Fact(string.Format(T.Get("rm.nmin"), mins)));
            else { var n = new Slide(1, Math.Max(60, laps), 1, Math.Max(1, laps), delegate (double v) { return v.ToString("0"); }); n.Changed += delegate (double v) { r["laps"] = (int)v; }; side.Add("laps", T.Get("rm.laps"), null, n); }
            string[] wv = { "dry", "changing", "rain" };
            if (ModTools.True(t, "rain")) side.Add("weather", T.Get("rm.weather"), null, Choice(Names("rm.w.", wv), Math.Max(0, Array.IndexOf(wv, ModTools.Str(r, "weather"))), delegate (int i) { r["weather"] = wv[i]; }));
            if (ModTools.True(t, "night"))
            {
                var hours = new string[24]; for (int h = 0; h < 24; h++) hours[h] = h + ":00";
                string now = ModTools.Str(r, "time"); var h2 = new Drop(hours, Array.IndexOf(hours, now == "" ? "12:00" : now), now); h2.Changed += delegate (int i) { r["time"] = hours[i]; }; side.Add("time", T.Get("rm.time"), null, h2);
            }
            string[] st = { "grid", "rolling" }; side.Add("start", T.Get("rm.start"), null, Choice(Names("rm.s.", st), ModTools.Str(r, "start") == "rolling" ? 1 : 0, delegate (int i) { r["start"] = st[i]; }));
            var pz = Js.Strings(r, "prize"); int first; if (pz.Count == 0 || !int.TryParse(pz[0], out first)) first = 0;
            var pn = new List<string>(); foreach (int m in Prizes) pn.Add(Js.Money(m));
            var pd = new Drop(pn.ToArray(), Array.IndexOf(Prizes, first), Js.Money(first)); pd.Changed += delegate (int i)
            {
                // The places after the first keep their share.
                var l = new List<int>(); foreach (string x in pz) { int v; if (int.TryParse(x, out v)) l.Add(first > 0 ? (int)((long)v * Prizes[i] / first) : 0); }
                if (l.Count == 0) l.Add(0); l[0] = Prizes[i]; r["prize"] = l; A.Later(side.Again);
            };
            side.Add("prize", T.Get("rm.prize"), null, pd);
            if (doc.Races.Count > 1) side.List.Children.Add(new Btn(T.Get("b.remove"), Look2.Plain, delegate { doc.Races.RemoveAt(k); Parts("r" + Math.Min(k, doc.Races.Count - 1)); }) { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(0, 18, 0, 0) });
        }

        string Temp()
        {
            string dir = Path.Combine(A.P.Root, ".gt5", "races"), f = Path.Combine(dir, "last.gt5race"); Directory.CreateDirectory(dir);
            File.WriteAllText(f, new JavaScriptSerializer().Serialize(doc.Out()), new UTF8Encoding(false));
            return f;
        }
        bool Whole()
        {
            if (doc == null) return false;
            if (doc.Name.Trim() == "") { A.Say(T.Get("rm.noname")); return false; }
            if (doc.Cars.Count == 0) { A.Say(T.Get("rm.nocars")); return false; }
            return true;
        }
        // A race mod that was put in is on, whatever a mod of its name was set to before.
        public static void Switches(Hub A, Dictionary<string, object> r)
        {
            var names = new List<string> { ModTools.Str(r, "mod"), ModTools.Str(r, "removed") }; names.AddRange(Js.Strings(r, "removed"));
            foreach (var w in ModTools.Rows(r, "where")) names.Add(ModTools.Str(w, "mod"));
            bool any = false;
            foreach (string n in names) if (n.StartsWith("race-", StringComparison.Ordinal)) { A.S.V.Remove("GT5_MOD_" + n.Replace("-", "_").ToUpperInvariant()); any = true; }
            if (any) A.Save();
            A.Mods.Touch();
        }
        void Install(bool over)
        {
            if (!Whole()) return;
            string called = doc.Name.Trim();
            var args = new List<string> { "install", Temp(), "--place", place.ToString(CultureInfo.InvariantCulture) }; if (over) args.Add("--replace");
            Js.Ask(A, "race_maker.py", args, delegate (Dictionary<string, object> r) { mine = called; Switches(A, r); s.CloseAll(); A.Say(string.Format(T.Get("rm.done"), called)); },
                delegate (Dictionary<string, object> r)
                {
                    if (over || ModTools.Str(r, "why") != "exists") return false;
                    s.Ask(string.Format(T.Get("rm.over"), called), null, T.Get("b.replace"), T.Get("b.cancel"), delegate { Install(true); }, null); return true;
                });
        }
        void MyGame() { if (Whole()) Js.Ask(A, "race_maker.py", new List<string> { "mygame", Temp() }, delegate { s.CloseAll(); A.Say(string.Format(T.Get("rm.done"), doc.Name.Trim())); }, null); }
        List<Entry> Menu()
        {
            var l = new List<Entry>();
            Action<Dictionary<string, object>> take = delegate (Dictionary<string, object> r) { var d = Js.Sub(r, "race"); if (d == null) return; doc = RaceDoc.From(d); mine = ""; Ready(); };
            l.Add(new Entry(T.Get("rm.paste"), delegate
            {
                string t = Outside.Paste();
                if (!t.ToUpperInvariant().StartsWith("GT5R-")) { A.Say(T.Get("rm.nocode")); return; }
                Js.Ask(A, "race_maker.py", new List<string> { "open", t }, take, null);
            }));
            l.Add(new Entry(T.Get("rm.load"), delegate { string f = Files2.One(T.Get("rm.filter") + "|*.gt5race"); if (f != null) Js.Ask(A, "race_maker.py", new List<string> { "check", f }, take, null); }));
            l.Add(null);
            l.Add(new Entry(T.Get("rm.code"), delegate
            {
                if (Whole()) Js.Ask(A, "race_maker.py", new List<string> { "code", Temp() }, delegate (Dictionary<string, object> r) { if (Outside.Copy(ModTools.Str(r, "code"))) A.Say(T.Get("copied")); }, null);
            }));
            l.Add(new Entry(T.Get("rm.save"), delegate
            {
                if (!Whole()) return;
                string f = Files2.Save(T.Get("rm.filter") + "|*.gt5race", doc.Name.Trim() + ".gt5race"), tmp = Temp(); if (f == null) return;
                Js.Ask(A, "race_maker.py", new List<string> { "check", tmp }, delegate { try { File.Copy(tmp, f, true); Files2.Show(f); } catch (Exception e) { A.Say(e.Message); } }, null);
            }));
            if (mine != "" || master) { l.Add(null); l.Add(new Entry(T.Get("b.remove"), delegate { Js.Ask(A, "race_maker.py", new List<string> { "remove", mine != "" ? mine : doc.Name.Trim() }, delegate (Dictionary<string, object> r) { Switches(A, r); s.CloseAll(); }, null); })); }
            return l;
        }
    }

    // The Seasonal Events of GT5\seasonal, one pack each: in the game or not, what is won, and the prize car.
    static class Seasonal
    {
        public static void Open(Shell s)
        {
            var A = s.A; var p = new RowList(); Layer l = null; bool open = true;
            List<Dictionary<string, object>> packs = new List<Dictionary<string, object>>(), results = new List<Dictionary<string, object>>(); string week = "";
            Action fill = null; Action read = null; Action<string> pack = null; Action showPack = null;
            fill = delegate
            {
                p.Children.Clear();
                foreach (var x in packs)
                {
                    string id = ModTools.Str(x, "id"); var r = Of(results, id); var under = new List<string>();
                    if (id == week) under.Add(T.Get("sea.now"));
                    if (ModTools.Str(x, "prize_car") != "") under.Add(string.Format(T.Get("sea.car"), A.Cars.Name(ModTools.Str(x, "prize_car"))));
                    p.Add(ModTools.Str(x, "title"), string.Join("  ·  ", under.ToArray()), new Goes(delegate { pack(id); }, ModTools.True(r, "in_game") ? T.Get("on") : ""));
                }
                s.Settle();
            };
            pack = delegate (string id)
            {
                var q = new RowList(); var x = Of(packs, id, "id"); Layer k = null;
                showPack = delegate
                {
                    var r = Of(results, id); q.Children.Clear(); bool page = ModTools.True(r, "page");   // on the game's own page: it keeps the wins and gives the car
                    var on = new OnOff(ModTools.True(r, "in_game"), T.Get("on"), T.Get("off")); on.S.Changed += delegate (bool v) { Do(A, v ? "install" : "remove", id, read); }; q.Add(T.Get("sea.ingame"), null, on);
                    var tr = Js.Strings(x, "tracks"); var rr = ModTools.Rows(r, "races");
                    for (int i = 0; i < tr.Count; i++)
                    {
                        int n = i; bool won = i < rr.Count && ModTools.True(rr[i], "won"); string lap = i < rr.Count ? Js.Lap(Js.Int(rr[i], "best_lap_ms", 0)) : "";
                        if (page) { q.Add(tr[i], (won ? T.Get("sea.won") : "") + (won && lap != "" ? "  \u00b7  " : "") + lap, null); continue; }
                        var w = new OnOff(won, T.Get("sea.won"), T.Get("sea.notwon")); w.S.Changed += delegate (bool v) { Js.Ask(A, "seasonal.py", new List<string> { "mark", id, (n + 1).ToString(CultureInfo.InvariantCulture), v ? "won" : "clear" }, delegate { read(); }, delegate (Dictionary<string, object> f) { A.Say(Js.Why(f, "", "")); read(); return true; }); };
                        q.Add(tr[i], lap, ModTools.True(r, "in_game") ? w : null);
                    }
                    string car = ModTools.Str(x, "prize_car");
                    if (car != "" && !page)
                    {
                        var b = new Btn(T.Get(ModTools.True(r, "claimed") ? "sea.got" : "sea.claim"), Look2.Plain, delegate { Do(A, "claim", id, delegate { A.Say(T.Get("sea.gift")); read(); }); }) { Width = Ui.Col, Active = ModTools.True(r, "all_won") && !ModTools.True(r, "claimed") };
                        q.Add(A.Cars.Name(car), null, new Buttons(b));
                    }
                    s.Settle();
                };
                showPack();
                k = s.Sheet2(ModTools.Str(x, "title"), new Scroll(q), 800, 560, delegate { showPack = null; });
            };
            read = delegate
            {
                Js.Ask(A, "seasonal.py", new List<string> { "list" }, delegate (Dictionary<string, object> r)
                {
                    packs = ModTools.Rows(r, "packs"); week = ModTools.Str(r, "this_week");
                    packs.Sort(delegate (Dictionary<string, object> a, Dictionary<string, object> b) { return (ModTools.Str(a, "id") == week ? 0 : 1) - (ModTools.Str(b, "id") == week ? 0 : 1); });
                    Js.Ask(A, "seasonal.py", new List<string> { "results" }, delegate (Dictionary<string, object> q) { if (!open) return; results = ModTools.Rows(q, "packs"); fill(); if (showPack != null) showPack(); }, null);
                }, null);
            };
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_SEASONAL_FILE");
            if (!string.IsNullOrEmpty(test)) { var r = ModTools.Json(File.ReadAllText(test)); packs = ModTools.Rows(r, "packs"); results = ModTools.Rows(r, "results"); week = ModTools.Str(r, "this_week"); fill(); }
            A.Cars.Want();
            l = s.Sheet2(T.Get("mk.seasonal"), new Scroll(p), 860, 600, delegate { open = false; });
            read();
        }
        static Dictionary<string, object> Of(List<Dictionary<string, object>> l, string id) { return Of(l, id, "pack"); }
        static Dictionary<string, object> Of(List<Dictionary<string, object>> l, string id, string key) { return l.Find(delegate (Dictionary<string, object> r) { return ModTools.Str(r, key) == id; }); }
        static void Do(Hub A, string what, string id, Action then) { Js.Ask(A, "seasonal.py", new List<string> { what, id }, delegate (Dictionary<string, object> r) { RaceMaker.Switches(A, r); then(); }, delegate (Dictionary<string, object> r) { A.Say(Js.Why(r, "", "")); then(); return true; }); }
    }

    // The Course Maker's tracks in the save: with their pictures, as files for others, and others' put in.
    static class Tracks
    {
        static readonly Regex Id = new Regex(@"^[A-Z]{4}\d{5}$");
        // The game's data folder in hdd0\game; null when it isn't there yet.
        public static string Usr(Hub A, out string id)
        {
            id = VersionWork.Sfo(Path.Combine(A.P.Gt5, "vfs", "PS3_GAME", "PARAM.SFO"), "TITLE_ID"); string games = Path.Combine(A.P.Gt5, "hdd0", "game");
            try
            {
                if (!Id.IsMatch(id ?? "") && Directory.Exists(games)) foreach (string g in Directory.GetDirectories(games)) if (Id.IsMatch(Path.GetFileName(g)) && Directory.Exists(Path.Combine(g, "USRDIR"))) { id = Path.GetFileName(g); break; }
                if (Id.IsMatch(id ?? "") && Directory.Exists(Path.Combine(games, id, "USRDIR"))) return Path.Combine(games, id, "USRDIR");
            }
            catch { }
            return null;
        }
        public static string Maker(Hub A) { return Path.Combine(Path.GetDirectoryName(Hub.Me), "GT5CourseMaker.exe"); }

        public static void Open(Shell s)
        {
            var A = s.A; string id, usr = Usr(A, out id); var p = new RowList(); bool open = true; Layer l = null;
            Action<List<string>, Action<string>> run = delegate (List<string> args, Action<string> ok)
            {
                string script = A.Script("course_tracks.py");
                if (A.Look) return;
                if (usr == null) { A.Say(T.Get("trk.nodata")); return; }
                if (!ModTools.Ready(A.P, script)) { A.Say(T.Get("t.missing")); return; }
                var a = new List<string> { script, "--save", Path.Combine(A.P.Gt5, "hdd0", "game") }; if (!string.IsNullOrEmpty(id)) { a.Add("--title-id"); a.Add(id); }
                a.AddRange(args);
                ModTools.Run(null, A.P, a, delegate (int code, string o, string e)
                {
                    if (code == 0) { ok(o); return; }
                    string why = ModTools.LastLine(e, o); foreach (string f in args) if (f.IndexOf('\\') > 0) why = why.Replace(f, Path.GetFileName(f));
                    A.Say(why.StartsWith("course_tracks: ") ? why.Substring(15) : why);
                });
            };
            Action read = null; Action<string> show = delegate (string json)
            {
                if (!open) return;
                p.Children.Clear(); int n = 0;
                foreach (var r in Rows(json))
                {
                    string slot = ModTools.Str(r, "slot"), title = ModTools.Str(r, "title"); if (slot == "") continue;
                    var m = Regex.Match(slot, @"(\d+)$"); string file = m.Success ? "course" + int.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture).ToString("D4") : slot; if (title == "") title = file;
                    var under = new List<string>(); foreach (string x in new[] { ModTools.Str(r, "author"), Km(r), ModTools.Str(r, "corners") == "" ? "" : string.Format(T.Get("trk.corners"), ModTools.Str(r, "corners")) }) if (x != "") under.Add(x);
                    string safe = Regex.Replace(title, "[\\\\/:*?\"<>|]", "").Trim();
                    var row = p.Add(title, string.Join("  ·  ", under.ToArray()), new Buttons(new Btn(T.Get("b.share"), Look2.Plain, delegate { string z = Files2.Save("Zip|*.zip", "GT5 track " + (safe != "" ? safe : file) + ".zip"); if (z != null) run(new List<string> { "export", slot, z }, delegate { Files2.Show(z); }); })));
                    row.Picture(usr == null ? null : Pic(Path.Combine(usr, "course", "M", file + ".png")) ?? Pic(Path.Combine(usr, "course", "L", file + ".png"))); n++;
                }
                if (n == 0) p.Children.Add(new Nothing(T.Get("trk.none"), null) { Margin = new Thickness(0, 120, 0, 0) });
                s.Settle();
            };
            read = delegate { run(new List<string> { "list" }, show); };
            var top = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 0, 12, 14) };
            if (File.Exists(Maker(A)) || A.Look) top.Children.Add(new Btn("GT5 Course Maker", Look2.Plain, delegate { try { System.Diagnostics.Process.Start(Maker(A), "--game \"" + A.P.Gt5 + "\""); s.CloseAll(); } catch { A.Say(T.Get("e.start")); } }));
            top.Children.Add(new Btn(T.Get("m.add"), Look2.Plain, delegate
            {
                if (A.Game.Up) { A.Say(T.Get("fail.game")); return; }
                string z = Files2.One("Zip|*.zip"); if (z != null) run(new List<string> { "import", z }, delegate { read(); });
            }) { Margin = new Thickness(10, 0, 0, 0) });
            var d = new DockPanel(); DockPanel.SetDock(top, Dock.Top); d.Children.Add(top); d.Children.Add(new Scroll(p));
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_TRACKS_FILE");
            if (!string.IsNullOrEmpty(test)) show(File.ReadAllText(test));
            l = s.Sheet2(T.Get("mk.tracks"), d, 860, 600, delegate { open = false; });
            read();
        }
        static List<Dictionary<string, object>> Rows(string json)
        {
            var l = new List<Dictionary<string, object>>();
            try
            {
                object d = new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.DeserializeObject(json); var top = d as Dictionary<string, object>;
                if (top != null && top.ContainsKey("tracks")) d = top["tracks"];
                foreach (object o in (IEnumerable)d) { var r = o as Dictionary<string, object>; if (r != null) l.Add(r); }
            }
            catch { }
            return l;
        }
        // The game keeps metres.
        static string Km(Dictionary<string, object> r)
        {
            object o; if (!r.TryGetValue("length", out o) || o == null) return ""; if (o is string) return (string)o;
            double m; try { m = Convert.ToDouble(o, CultureInfo.InvariantCulture); } catch { return ""; }
            return m <= 0 ? "" : (m >= 100 ? m / 1000.0 : m).ToString("0.0", CultureInfo.CurrentCulture) + " " + T.Get("unit.km");
        }
        public static BitmapSource Pic(string file)
        {
            try { if (!File.Exists(file)) return null; var b = new BitmapImage(); b.BeginInit(); b.CacheOption = BitmapCacheOption.OnLoad; b.CreateOptions = BitmapCreateOptions.IgnoreImageCache; b.DecodePixelHeight = 128; b.UriSource = new Uri(file); b.EndInit(); b.Freeze(); return b; }
            catch { return null; }
        }
    }
}
