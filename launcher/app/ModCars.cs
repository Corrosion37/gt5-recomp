// Mods > Create: a car's figures, another car's engine, cars that keep the game's own engine sound, and changes to the events.
// Each writes its own mod (car-stats, engine-swap, event-changes) or setting as soon as something is changed.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text.RegularExpressions;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    // Every car of the game, the changed ones first, for a mod with a "cars" part.
    class CarMod
    {
        public Shell S; public ModFile M; public string Title;
        public string Every;                                    // the name of the line for all cars at once; null: there is none
        public Func<string, string> Sum;                        // what is changed about a car, in a few words
        public Action<string, Action> Edit;                     // a car's own window; the second thing: the table once more
        Hub A { get { return S.A; } }
        public string NameOf(string label) { return label == "*" ? Every ?? "*" : A.Cars.Name(label); }

        public void Open()
        {
            if (M.Bad) { A.Say(T.Get("mods.in.f.badjson")); return; }
            A.Cars.Want();
            if (A.Cars.List().Count == 0 && M.Part.Count == 0) { S.Sheet2(Title, A.Cars.None(S), 1000, 620, null); return; }
            var t = new Table();
            Action fill = delegate
            {
                var l = new List<Line>(); var changed = new List<string>(M.Part.Keys);
                changed.Sort(delegate (string a, string b) { return a == "*" ? -1 : b == "*" ? 1 : string.Compare(NameOf(a), NameOf(b), StringComparison.CurrentCultureIgnoreCase); });
                if (changed.Count > 0) l.Add(new Line { Head = true, Name = T.Get("mk.changed") });
                foreach (string c in changed) l.Add(LineOf(c));
                if (changed.Count > 0) l.Add(new Line { Head = true, Name = T.Get("mk.all") });
                if (Every != null && !M.Has("*")) l.Add(LineOf("*"));
                foreach (var c in A.Cars.List()) if (!M.Part.ContainsKey(c.Label)) l.Add(LineOf(c.Label));
                t.List.Set(l);
            };
            fill(); A.Cars.Changed += fill;
            t.List.Pick += delegate (Line x) { Edit(x.Id, fill); };
            t.List.Menu = delegate (Line x) { return new[] { new Entry(T.Get("b.remove"), delegate { M.Remove(x.Id); Save(); fill(); }) }; };
            S.Sheet2(Title, t, 1000, 620, delegate { A.Cars.Changed -= fill; });
        }
        Line LineOf(string label)
        {
            var c = A.Cars.Of(label); var x = c != null ? Cars.LineOf(c) : new Line { Id = label, Name = NameOf(label) };
            x.Plain = !M.Part.ContainsKey(label);
            if (!x.Plain) x.Right = Sum(label);
            return x;
        }
        public void Save() { string why = M.Save(); if (why != null) A.Say(why); }
        // A line for a number of the game: empty is the game's own (figure: what that is, when it is known).
        public Row Number(RowList p, string key, string field, string name, double figure)
        {
            string hint = figure > 0 ? figure.ToString("0.##", CultureInfo.CurrentCulture) : T.Get("original");
            return p.Add(T.Get(name), null, Typed(A, M.Get(key, field), hint, delegate (string v) { M.Set(key, field, v, false); Save(); }, field == "power" ? 65535 : 0));
        }
        public static FieldValue Typed(Hub A, string now, string hint, Action<string> take, double most = 0)       // most: the game holds no more (a car's power has 16 bits)
        {
            FieldValue f = null;
            f = RowList.Typed(now, hint, 16, delegate (string s)
            {
                string v = Change.Read(s);
                double n;
                if (v == null) { A.Say(string.Format(T.Get("cs.bad"), s)); return false; }
                if (most > 0 && double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out n) && n > most) { A.Say(string.Format(T.Get("cs.toomuch"), most.ToString("#,0", CultureInfo.CurrentCulture))); return false; }
                f.F.Box.Text = v; take(v); return true;
            });
            return f;
        }
        public static string Short(string key) { return Regex.Replace(T.Get(key), @"\s*[(（].*$", ""); }
    }

    static class CarStats
    {
        static readonly string[] Fields = { "weight", "power", "torque", "rev_limit", "drag", "front_weight", "price", "final_drive", "gear_max_speed" };
        static readonly string[] Names = { "cs.weight", "cs.power", "cs.torque", "cs.revlimit", "cs.drag", "cs.frontw", "cs.price", "cs.finaldrive", "cs.gearmax" };
        public static void Open(Shell s)
        {
            var m = new CarMod { S = s, M = new ModFile(s.A, "car-stats", "cars", true), Title = T.Get("mk.cars"), Every = T.Get("car.every") };
            m.Sum = delegate (string car)
            {
                var l = new List<string>();
                for (int i = 0; i < Fields.Length; i++) { string v = m.M.Get(car, Fields[i]); if (v != "") l.Add(CarMod.Short(Names[i]) + " " + v); }
                return l.Count > 3 ? string.Join("  ·  ", l.GetRange(0, 3).ToArray()) + "  ·  ..." : string.Join("  ·  ", l.ToArray());
            };
            m.Edit = delegate (string car, Action again)
            {
                var c = s.A.Cars.Of(car); var p = new RowList();
                for (int i = 0; i < Fields.Length; i++) m.Number(p, car, Fields[i], Names[i], c == null ? 0 : i == 0 ? c.Kg : i == 1 ? c.Ps : i == 2 ? c.Kgfm : i == 3 ? c.Rpm : 0);
                s.Sheet2(m.NameOf(car), new Scroll(p), 760, -596, again);
            };
            m.Open();
        }
    }

    // A car with another car's engine: "engine" is that car, "engine_sound" the car itself when it keeps its sound, "weight" in kg.
    static class EngineSwaps
    {
        public static void Open(Shell s)
        {
            var m = new CarMod { S = s, M = new ModFile(s.A, "engine-swap", "cars", true), Title = T.Get("mk.engines") };
            m.Sum = delegate (string car)
            {
                string e = m.M.Get(car, "engine"), w = m.M.Get(car, "weight");
                return (e != "" ? s.A.Cars.Name(e) : "") + (e != "" && w != "" ? "  ·  " : "") + (w != "" ? CarMod.Short("cs.weight") + " " + w : "");
            };
            m.Edit = delegate (string car, Action again) { new Swap(m, car).Open(again); };
            m.Open();
        }
        class Swap
        {
            readonly CarMod m; readonly string car; readonly Hub A; readonly RowList p = new RowList();
            public Swap(CarMod m, string car) { this.m = m; this.car = car; A = m.S.A; }
            public void Open(Action again) { Fill(); m.S.Sheet2(m.NameOf(car), new Scroll(p), 760, 540, again); }
            void Set(string field, string v, bool text) { m.M.Set(car, field, v, text); m.Save(); Fill(); m.S.Settle(); }
            static string Now(double a, double b, string f) { string x = a > 0 ? a.ToString(f, CultureInfo.CurrentCulture) : "?", y = b > 0 ? b.ToString(f, CultureInfo.CurrentCulture) : "?"; return x == y ? x : x + "  \u2192  " + y; }
            void Fill()
            {
                var was = m.S.Current as Row; string at = was != null && p.Children.Contains(was) ? was.Say : null;
                p.Children.Clear();
                string engine = m.M.Get(car, "engine"), weight = m.M.Get(car, "weight"); bool own = engine != "" && m.M.Get(car, "engine_sound") == car;
                var pick = new Btn(engine == "" ? T.Get("original") : A.Cars.Name(engine), Look2.Plain, delegate { A.Cars.Pick(m.S, T.Get("es.donor"), delegate (Car c) { Set("engine", c.Label == car ? "" : c.Label, true); if (c.Label == car) Set("engine_sound", "", true); }); }) { Width = Ui.Col };
                p.Add(T.Get("es.donor"), null, new Buttons(pick));
                if (engine != "")
                {
                    var seg = new Segments(new[] { T.Get("es.sound.donor"), T.Get("es.sound.own") }, own ? 1 : 0);
                    seg.Changed += delegate (int i) { Set("engine_sound", i == 1 ? car : "", true); };
                    p.Add(T.Get("es.sound"), null, seg);
                }
                var a = A.Cars.Of(car); var b = A.Cars.Of(engine) ?? a;
                p.Add(T.Get("cs.weight"), null, CarMod.Typed(A, weight, a != null && a.Kg > 0 ? a.Kg.ToString("0", CultureInfo.CurrentCulture) : T.Get("original"), delegate (string v) { m.M.Set(car, "weight", v, false); m.Save(); A.Later(Fill); }));
                if (a != null && a.Ps > 0)
                {
                    double kg = After(a.Kg, weight);
                    p.Add(T.Get("cs.power"), null, new Fact(Now(a.Ps, b.Ps, "0")));
                    p.Add(T.Get("cs.torque"), null, new Fact(Now(a.Kgfm, b.Kgfm, "0.0")));
                    p.Add(T.Get("cs.revlimit"), null, new Fact(Now(a.Rpm, b.Rpm, "0")));
                    if (a.Kg > 0 && kg > 0) p.Add(T.Get("es.ppt"), null, new Fact(Now(a.Ps * 1000 / a.Kg, b.Ps * 1000 / kg, "0")));
                }
                m.S.Settle();
                if (at != null) foreach (var u in p.Children) { var r = u as Row; if (r != null && r.Say == at) { m.S.Put(r, m.S.ByKeys); break; } }
            }
            static double After(double kg, string v)
            {
                double n; if (v == "") return kg;
                if (!double.TryParse(v.TrimStart('x', '+'), NumberStyles.Float, CultureInfo.InvariantCulture, out n)) return kg;
                return v[0] == 'x' ? kg * n : v[0] == '+' || v[0] == '-' ? kg + n : n;
            }
        }
    }

    // The cars that keep the game's own engine sound while the Sound mod is on. A sound has a number (car_specs.txt); cars with the same one go together.
    static class EngineSounds
    {
        const string Key = "GT5_SOUND_ORIGINAL";
        public static SortedDictionary<int, bool> Chosen(string v)
        {
            var d = new SortedDictionary<int, bool>(); int n;
            foreach (string x in (v ?? "").Split(new[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries)) if (int.TryParse(x, NumberStyles.None, CultureInfo.InvariantCulture, out n) && n >= 1 && n <= 99999) d[n] = true;
            return d;
        }
        public static void Open(Shell s)
        {
            var A = s.A; A.Cars.Want();
            var on = Chosen(A.S.Get(Key)); var t = new Table(); int n;
            Action fill = delegate
            {
                var l = new List<Line>();
                foreach (var c in A.Cars.List()) if (int.TryParse(c.Sound, NumberStyles.None, CultureInfo.InvariantCulture, out n) && n > 0) { var x = Cars.LineOf(c); x.Tick = on.ContainsKey(n); l.Add(x); }
                t.List.Set(l);
            };
            fill();
            if (t.List.Lines.Count == 0) { s.Sheet2(T.Get("mk.sounds"), A.Cars.None(s), 1000, 620, null); return; }
            A.Cars.Changed += fill;
            t.List.Pick += delegate (Line x)
            {
                int k = int.Parse(((Car)x.Tag).Sound, CultureInfo.InvariantCulture);
                if (on.ContainsKey(k)) on.Remove(k); else on[k] = true;
                var l = new List<string>(); foreach (int i in on.Keys) l.Add(i.ToString(CultureInfo.InvariantCulture));
                A.S.Set(Key, string.Join(",", l.ToArray())); A.Save();
                foreach (var y in t.List.Lines) y.Tick = on.ContainsKey(int.Parse(((Car)y.Tag).Sound, CultureInfo.InvariantCulture));
                t.List.Again();
            };
            s.Sheet2(T.Get("mk.sounds"), t, 1000, 620, delegate { A.Cars.Changed -= fill; });
        }
    }

    // Changes to every event at once: "*" has the numbers, "aspec_race/*" the start. Entries for single files, written by hand, stay.
    static class EventChanges
    {
        const string Name = "event-changes", Start = "aspec_race/*";
        static readonly string[] Fields = { "prize", "experience", "opponents", "catch_up" }, Names = { "ev.prize", "ev.exp", "ev.opp", "ev.catch" };
        public static void Open(Shell s)
        {
            var A = s.A; var m = new ModFile(A, Name, "events", true); var p = new RowList();
            if (m.Bad) { A.Say(T.Get("mods.in.f.badjson")); return; }
            Action save = delegate { string why = m.Save(); if (why != null) A.Say(why); };
            for (int i = 0; i < Fields.Length; i++) { string f = Fields[i]; p.Add(T.Get(Names[i]), null, CarMod.Typed(A, m.Get("*", f), T.Get("original"), delegate (string v) { m.Set("*", f, v, false); save(); })); }
            string field = m.Get(Start, "start") == "" && m.Get(Start, "start_type") != "" ? "start_type" : "start", now = m.Get(Start, field).ToLowerInvariant();
            string[] vals = { "", "grid", "rolling" }, names = { T.Get("original"), T.Get("ev.start.grid"), T.Get("ev.start.rolling") };
            int at = now.StartsWith("rolling") ? 2 : now == "grid" ? 1 : 0;
            Action<int> pick = delegate (int i) { m.Set(Start, "start_type", "", true); m.Set(Start, "start", vals[i], true); save(); };
            Value v2;
            if (Segments.Fit(names)) { var seg = new Segments(names, at); seg.Changed += pick; v2 = seg; } else { var d = new Drop(names, at, ""); d.Changed += pick; v2 = d; }
            p.Add(T.Get("ev.start"), null, v2);
            s.Sheet2(T.Get("mk.events"), new Scroll(p), 760, -500, null);
        }

        static readonly Regex Value = new Regex(@"^\s*((x|X|\*)?\d+(\.\d+)?|[+-]\d+(\.\d+)?)\s*$");
        // The laps were in this mod until 23 Dec 2026 and are the setting GT5_RACE_LAPS now: an old value is brought over. True when the setting
        // changed. Only when the mod is on (off, its laps don't count either) and nothing is chosen yet. The mod's file goes when nothing else is in it.
        public static bool MoveLaps(Paths p, Settings s)
        {
            try
            {
                string dir = Path.Combine(p.Mods, Name), f = Path.Combine(dir, "mod.json"), on = s.Get("GT5_MOD_EVENT_CHANGES");
                if (!File.Exists(f) || on == "0") return false;
                string text = File.ReadAllText(f);
                if (text.IndexOf("\"laps\"", StringComparison.Ordinal) < 0) return false;
                object o;
                var d = new System.Web.Script.Serialization.JavaScriptSerializer().Deserialize<Dictionary<string, object>>(text);
                var ev = d != null && d.TryGetValue("events", out o) ? o as Dictionary<string, object> : null;
                var star = ev != null && ev.TryGetValue("*", out o) ? o as Dictionary<string, object> : null;
                if (star == null || !star.TryGetValue("laps", out o) || o == null || on != "1" && !ModTools.True(d, "default")) return false;
                string v = Convert.ToString(o, CultureInfo.InvariantCulture).Trim();
                bool take = s.Get("GT5_RACE_LAPS") == "" && Value.IsMatch(v);
                if (take)
                {
                    s.Set("GT5_RACE_LAPS", v.StartsWith("X") || v.StartsWith("*") ? "x" + v.Substring(1) : v);
                    s.Save();   // first: a value is never in neither place
                }
                star.Remove("laps"); if (star.Count == 0) ev.Remove("*"); if (ev.Count == 0) d.Remove("events");
                if (ModFile.Empty(d, "events")) { File.Delete(f); if (Directory.GetFileSystemEntries(dir).Length == 0) Directory.Delete(dir); }
                else Settings.WriteWhole(f, ModFile.Json(d, 0) + "\n");
                return take;
            }
            catch { return false; }
        }
    }
}
