// The race maker's first page: the races one has made, and ready ones to begin with: fields that make a close race, on a track they suit.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    static class RaceHome
    {
        // A kind of race: which cars, where, how long. The field is as many of them as are closest to each other.
        class Kind { public string Name, Track, Time = "12:00", Weather = "dry"; public int Laps; public Predicate<Car> Cars; }
        static bool Any(string s, params string[] of) { foreach (string x in of) if (s == x) return true; return false; }
        static bool In(Car c, params string[] of) { foreach (string x in of) if (c.Full.IndexOf(x, StringComparison.OrdinalIgnoreCase) >= 0) return true; return false; }
        static bool Race1(Car c) { return In(c, "Race Car", "LM ", "(SUPER GT)", "(JGTC)", "GT500", "Rally Car", "Touring Car", "Stealth", "Racing", "Le Mans", "#", " RM ", "DTM"); }
        static readonly Kind[] Kinds = {
            new Kind { Name = "rr.kei", Track = "tsukuba", Laps = 5, Cars = delegate (Car c) { return c.Ps >= 45 && c.Ps <= 66 && c.Kg <= 950 && c.Year >= 1985; } },
            new Kind { Name = "rr.muscle", Track = "laguna", Laps = 4, Cars = delegate (Car c) { return !Race1(c) && c.Year >= 1960 && c.Year <= 1975 && Any(c.Maker, "Chevrolet", "Dodge", "Ford", "Shelby", "Pontiac", "Plymouth", "Buick", "Mercury"); } },
            new Kind { Name = "rr.hatch", Track = "trialmt", Laps = 4, Cars = delegate (Car c) { return !Race1(c) && c.Drive == "FF" && c.Ps >= 150 && c.Ps <= 240 && c.Kg <= 1350; } },
            new Kind { Name = "rr.super", Track = "monza", Laps = 3, Cars = delegate (Car c) { return !Race1(c) && c.Ps >= 450 && c.Ps <= 720 && Any(c.Maker, "Ferrari", "Lamborghini", "Pagani", "Maserati", "McLaren", "Mercedes-Benz", "Jaguar", "RUF", "Aston Martin", "Ford", "Audi", "Lexus", "Nissan", "Chevrolet", "Dodge", "BMW"); } },
            new Kind { Name = "rr.night", Track = "sarthe2009_daynight", Time = "23:00", Laps = 2, Cars = delegate (Car c) { return Race1(c) && c.Kg > 0 && c.Kg < 960 && c.Ps >= 550 && c.Drive != "FF"; } },
            new Kind { Name = "rr.rally", Track = "eiger_short", Laps = 4, Cars = delegate (Car c) { return !Race1(c) && c.Drive == "4WD" && c.Year >= 1987 && Any(c.Maker, "Subaru", "Mitsubishi", "Lancia") && c.Ps >= 240 && c.Ps <= 330; } },
            new Kind { Name = "rr.classic", Track = "rome", Laps = 3, Cars = delegate (Car c) { return !Race1(c) && c.Year >= 1955 && c.Year <= 1978 && c.Ps >= 60 && c.Ps <= 170 && c.Kg < 1200; } },
            new Kind { Name = "rr.rain", Track = "suzuka_wet", Weather = "rain", Laps = 3, Cars = delegate (Car c) { return !Race1(c) && c.Drive == "FR" && c.Year >= 1989 && c.Ps >= 250 && c.Ps <= 330; } },
            new Kind { Name = "rr.gt500", Track = "new_fisco_gt", Laps = 4, Cars = delegate (Car c) { return In(c, "(SUPER GT)", "(JGTC)", "GT500") && c.Ps >= 440; } },
            new Kind { Name = "rr.oval", Track = "daytona", Laps = 10, Cars = delegate (Car c) { return In(c, "#") && Any(c.Maker, "Chevrolet", "Ford", "Toyota") && c.Ps > 800; } },
            new Kind { Name = "rr.onemake", Track = "autumn", Laps = 4, Cars = delegate (Car c) { return !Race1(c) && In(c, "Roadster", "MX-5") && c.Maker == "Mazda"; } },
            new Kind { Name = "rr.slow", Track = "mini", Laps = 3, Cars = delegate (Car c) { return c.Ps >= 10 && c.Ps <= 36; } } };

        // Out of the cars of a kind the sixteen in a row of strength that are closest together; of the same name only one.
        static List<Car> Field(List<Car> all, Predicate<Car> of, int seed)
        {
            var l = new List<Car>(); var names = new Dictionary<string, bool>();
            foreach (var c in all) if (c.Strength > 0 && !c.Label.StartsWith("gt5_", StringComparison.Ordinal) && of(c) && !names.ContainsKey(c.Full)) { names[c.Full] = true; l.Add(c); }
            l.Sort(delegate (Car a, Car b) { int n = a.Strength.CompareTo(b.Strength); return n != 0 ? n : string.CompareOrdinal(a.Label, b.Label); });
            const int Many = 16; if (l.Count <= Many) return l;
            int at = 0; double best = double.MaxValue; for (int i = 0; i + Many <= l.Count; i++) { double x = l[i + Many - 1].Strength / l[i].Strength; if (x < best) { best = x; at = i; } }
            if (seed != 0) at = new Random(seed).Next(l.Count - Many + 1);
            return l.GetRange(at, Many);
        }
        static RaceDoc Made(string name, string track, int laps, string time, string weather, List<Car> cars)
        {
            var d = new RaceDoc { Name = name }; var r = RaceDoc.NewRace(track); r["laps"] = laps; r["time"] = time; r["weather"] = weather; d.Races.Add(r); double top = 0;
            foreach (var c in cars) { d.Cars.Add(c.Label); top = Math.Max(top, c.Ps); }
            if (top > 0) d.Rules["max_power"] = (int)(Math.Ceiling(top * 1.03 / 10) * 10);             // the player no stronger than the strongest of them
            return d;
        }

        public static void Show(Shell s, Action<string> shot) { Open(s); shot("races"); var c = Shots.Find<CarCard>(s.Over, 0); if (c != null) { c.Press(); shot("races_ready"); var d = Shots.Find<Side>(s.Over, 0); if (d != null) { d.Open("r0"); shot("races_race"); var g = Shots.Find<Goes>(s.Over, 0); if (g != null) { g.Do(); shot("races_track"); s.Close(s.TopLayer); } d.Open("event"); g = Shots.Find<Goes>(s.Over, 0); if (g != null) { g.Do(); shot("races_cars"); } } } s.CloseAll(); }
        public static void Open(Shell s)
        {
            var A = s.A; A.Cars.Want(); var p = new StackPanel { Margin = new Thickness(4, 0, 12, 20) }; var scroll = new Scroll(p); Layer l = null; Action fill = null;
            if (A.Cars.List().Count == 0) { l = s.Sheet2(T.Get("mk.races"), A.Cars.None(s, delegate { s.Close(l); Open(s); }), 1048, 640, null); return; }
            fill = delegate
            {
                int mark = Kept.Of(s, p); p.Children.Clear(); var mine = A.Mods.List().FindAll(delegate (ModInfo m) { return m.Folder.StartsWith("race-", StringComparison.OrdinalIgnoreCase); });
                var top = new DockPanel { Margin = new Thickness(0, 0, 0, 14), LastChildFill = false }; var add = new Btn(T.Get("rr.new"), Look2.Main, delegate { RaceMaker.New(s, null); }); DockPanel.SetDock(add, Dock.Right); top.Children.Add(add);
                var luck = new Btn(T.Get("rr.luck"), Look2.Plain, delegate { RaceMaker.New(s, Luck(A)); }) { Margin = new Thickness(0, 0, 10, 0) }; DockPanel.SetDock(luck, Dock.Right); top.Children.Add(luck);
                var h = CarCard.Head(T.Get(mine.Count > 0 ? "rr.yours" : "rr.ready")); top.Children.Add(h); p.Children.Add(top);
                if (mine.Count > 0)
                {
                    var w = new WrapPanel(); foreach (var m in mine) { var c = Mine(s, m, fill); if (c != null) w.Children.Add(c); } p.Children.Add(w);
                    var h2 = CarCard.Head(T.Get("rr.ready")); h2.Margin = new Thickness(0, 12, 0, 14); p.Children.Add(h2);
                }
                var ready = new WrapPanel(); p.Children.Add(ready);
                foreach (var k in Kinds)
                {
                    var cars = Field(A.Cars.List(), k.Cars, 0); if (cars.Count < 5) continue; var kind = k; double lo = cars[0].Ps, hi = cars[0].Ps; foreach (var c in cars) { lo = Math.Min(lo, c.Ps); hi = Math.Max(hi, c.Ps); }
                    Car face = cars[cars.Count / 2]; foreach (var c in cars) if (c.Level > 0 && GamePics.Car(A.P, c.Label) != null) { face = c; break; }
                    ready.Children.Add(new CarCard(A.P, new CarGrid.Item { C = face, Track = k.Track, Name = T.Get(k.Name), Corner = CarLook.Num(lo) + (hi > lo ? " \u2013 " + CarLook.Num(hi) : "") + " PS", Under = Track(k.Track) + "  \u00b7  " + string.Format(T.Get(k.Laps == 1 ? "cr.lap" : "cr.laps"), k.Laps) },
                        delegate { RaceMaker.New(s, Made(T.Get(kind.Name), kind.Track, kind.Laps, kind.Time, kind.Weather, cars)); }));
                }
                s.Settle(); Kept.Back(s, p, mark);
            };
            fill(); A.Mods.Changed += fill; A.Cars.Changed += fill;
            l = s.Sheet2(T.Get("mk.races"), scroll, 1048, 640, delegate { A.Mods.Changed -= fill; A.Cars.Changed -= fill; });
        }
        static readonly Dictionary<string, string> Names = new Dictionary<string, string> {
            { "tsukuba", "Tsukuba" }, { "laguna", "Laguna Seca" }, { "trialmt", "Trial Mountain" }, { "monza", "Monza" }, { "sarthe2009_daynight", "Circuit de la Sarthe" }, { "eiger_short", "Eiger Nordwand" }, { "rome", "Rome" },
            { "suzuka_wet", "Suzuka" }, { "new_fisco_gt", "Fuji Speedway" }, { "daytona", "Daytona" }, { "autumn", "Autumn Ring" }, { "mini", "Autumn Ring Mini" } };
        static string Track(string t) { string n; return Names.TryGetValue(t, out n) ? n : t; }
        // A race nobody chose: any track, any strength, cars that are about as strong.
        static RaceDoc Luck(Hub A)
        {
            var rnd = new Random(); var on = new List<string>(Names.Keys); string t = on[rnd.Next(on.Count)]; var cars = Field(A.Cars.List(), delegate (Car c) { return !Race1(c) && c.Ps >= 60; }, rnd.Next(1, int.MaxValue));
            return Made(T.Get("rr.luck"), t, rnd.Next(2, 6), t == "sarthe2009_daynight" ? "21:00" : "12:00", t == "suzuka_wet" ? "rain" : "dry", cars);
        }
        static CarCard Mine(Shell s, ModInfo m, Action again)
        {
            var A = s.A; RaceDoc d = null; int place = -1;
            try { var c = Js.Sub(ModFile.Read(File.ReadAllText(Path.Combine(m.Dir, "mod.json"))), "custom_race"); var r = Js.Sub(c, "race"); if (r != null) { d = RaceDoc.From(r); place = Js.Int(c, "place", -1); } } catch { }
            if (d == null || d.Races.Count == 0) return null; string track = ModTools.Str(d.Races[0], "track");
            var x = new CarCard(A.P, new CarGrid.Item { C = d.Cars.Count > 0 ? A.Cars.Of(d.Cars[0]) : null, Track = track, Name = d.Name, Corner = A.Mods.IsOn(m) ? "" : T.Get("off"), Under = d.Races.Count > 1 ? string.Format(T.Get("rr.races"), d.Races.Count) : CareerRaces.Laps(d.Races[0]) + "  \u00b7  " + string.Format(T.Get("rm.ncars"), d.Count) },
                delegate { if (!RaceMaker.Edit(s, m)) A.Say(T.Get("mods.in.f.badjson")); });
            x.Menu = delegate { return new[] { new Entry(T.Get("b.remove"), delegate { s.Ask(string.Format(T.Get("sure.remove"), d.Name), null, T.Get("b.remove"), T.Get("b.cancel"), delegate { Js.Ask(A, "race_maker.py", new List<string> { "remove", d.Name }, delegate (Dictionary<string, object> r) { RaceMaker.Switches(A, r); again(); }, null); }, null); }) }; };
            return x;
        }
    }
}
