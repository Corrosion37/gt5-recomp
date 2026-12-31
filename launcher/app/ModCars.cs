// The mods about cars: a car's figures, another car's engine, cars that keep the game's own engine sound; and changes to the events.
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
    // The cars a mod changes, as cards; ideas, where there are none or few yet; and the way to all the others.
    class CarMod
    {
        public Shell S; public ModFile M; public string Title, New;     // New: the button that picks another car
        public string Every;                                    // the name of the card for all cars at once; null: there is none
        public string Head;                                     // over the changed ones
        public Func<string, CarGrid.Item> Card;                 // a changed car: what its card says
        public Action<string, Action> Edit;                     // a car's own window; the second thing: this one once more
        public Func<List<CarCard>> Ideas; public string IdeasHead;
        Hub A { get { return S.A; } }
        public string NameOf(string label) { return label == "*" ? Every ?? "*" : A.Cars.Name(label); }

        public void Open()
        {
            if (M.Bad) { A.Say(T.Get("mods.in.f.badjson")); return; }
            A.Cars.Want(); Layer l = null;
            if (A.Cars.List().Count == 0 && M.Part.Count == 0) { l = S.Sheet2(Title, A.Cars.None(S, delegate { S.Close(l); Open(); }), 1048, 640, null); return; }
            var p = new StackPanel { Margin = new Thickness(4, 0, 12, 20) }; var scroll = new Scroll(p); Action fill = null;
            fill = delegate
            {
                double off = scroll.View.VerticalOffset; var cur = S.Current as CarCard; string at = cur == null ? null : cur.Say;
                int mark = Kept.Of(S, p); p.Children.Clear(); var changed = new List<string>(M.Part.Keys);
                changed.Sort(delegate (string a, string b) { return a == "*" ? -1 : b == "*" ? 1 : string.Compare(NameOf(a), NameOf(b), StringComparison.CurrentCultureIgnoreCase); });
                var add = new Btn(New, Look2.Main, delegate { Pick(fill); }) { HorizontalAlignment = HorizontalAlignment.Right };
                var top = new Grid { Margin = new Thickness(0, 0, 0, 14) }; top.Children.Add(CarCard.Head(changed.Count > 0 || Every != null ? Head : IdeasHead)); top.Children.Add(add); p.Children.Add(top);
                if (changed.Count > 0 || Every != null)
                {
                    var w = new WrapPanel(); if (Every != null && !M.Has("*")) w.Children.Add(Made("*", fill)); foreach (string c in changed) w.Children.Add(Made(c, fill)); p.Children.Add(w);
                    if (Ideas != null) { var h = CarCard.Head(IdeasHead); h.Margin = new Thickness(0, 12, 0, 14); p.Children.Add(h); }
                }
                if (Ideas != null) { var w = new WrapPanel(); foreach (var c in Ideas()) w.Children.Add(c); p.Children.Add(w); }
                S.Settle(); scroll.View.ScrollToVerticalOffset(off);
                if (at != null) foreach (var x in S.All()) if (x is CarCard && x.Say == at) { S.Put(x, S.ByKeys); return; }
                Kept.Back(S, p, mark);
            };
            fill(); A.Cars.Changed += fill;
            l = S.Sheet2(Title, scroll, 1048, 640, delegate { A.Cars.Changed -= fill; });
        }
        CarCard Made(string label, Action again)
        {
            var x = Card(label); x.C = A.Cars.Of(label); if (x.Name == null) x.Name = NameOf(label);
            var c = new CarCard(A.P, x, delegate { Edit(label, again); });
            if (M.Part.ContainsKey(label)) c.Menu = delegate { return new[] { new Entry(T.Get("b.remove"), delegate { M.Remove(label); Save(); again(); }) }; };
            return c;
        }
        public void Pick(Action again) { CarBook.Open(S, T.Get("cm.which"), null, delegate (Car c) { Edit(c.Label, again); }); }
        public void Save() { string why = M.Save(); if (why != null) A.Say(why); }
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
        // What a figure becomes: "900" sets, "x1.5" multiplies, "+20" and "-20" add.
        public static double After(double was, string v)
        {
            double n; if (string.IsNullOrEmpty(v) || !double.TryParse(v.TrimStart('x', '+'), NumberStyles.Float, CultureInfo.InvariantCulture, out n)) return was;
            return v[0] == 'x' ? was * n : v[0] == '+' || v[0] == '-' ? Math.Max(0, was + n) : n;
        }
        // The car of the game that is about as strong for its weight: "like a ...". null: none is as strong.
        public static Car Like(Hub A, double strength, string but)
        {
            Car best = null; double d = double.MaxValue, top = 0;
            foreach (var c in A.Cars.List()) { double s = c.Strength; if (s <= 0 || c.Label == but || c.Label.StartsWith("gt5_", StringComparison.Ordinal) || c.Maker == "Gran Turismo") continue; top = Math.Max(top, s); double e = Math.Abs(Math.Log(s / strength)); if (e < d) { d = e; best = c; } }
            return strength > top * 1.08 ? null : best;
        }
        // "About as fast as a", with that car's photo.
        public static FrameworkElement LikeRow(Hub A, double strength, string but)
        {
            if (strength <= 0) return new Border();
            var like = Like(A, strength, but); var p = new DockPanel { Margin = new Thickness(0, 14, 0, 0) };
            if (like == null) { p.Children.Add(Ui.Label(T.Get("cm.top"), 13.5, Ui.Text)); return p; }
            var pic = CarLook.Photo(A.P, like, 107, 60); DockPanel.SetDock(pic, Dock.Left); p.Children.Add(pic);
            var t = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(14, 0, 0, 0) }; t.Children.Add(Ui.Label(T.Get("cm.like"), 12.5, Ui.Dim)); var n = Ui.Bold(like.Full, 14, Ui.Text); n.Margin = new Thickness(0, 2, 0, 0); t.Children.Add(n); p.Children.Add(t);
            return p;
        }
    }

    // A car's own window: its photo at the left with what belongs under it, its figures and what can be changed at the right. Drawn again after each change;
    // the row one was in stays.
    class CarFile
    {
        public readonly StackPanel Left = new StackPanel { Width = 336 }, Right = new StackPanel { Margin = new Thickness(0, 0, 14, 12) }; readonly Shell S; readonly Hub A; readonly Car car; public Action Fill = delegate { };
        public RowList Rows; readonly Scroll scroll;
        public CarFile(Shell s, Car c) { S = s; A = s.A; car = c; scroll = new Scroll(Right); }
        public void Open(string title, Action closed)
        {
            var d = new DockPanel(); Left.Margin = new Thickness(0, 0, 32, 0); DockPanel.SetDock(Left, Dock.Left); d.Children.Add(Left); d.Children.Add(scroll);
            Again(); S.Sheet2(title, d, 1048, 640, closed);
        }
        public void Again()
        {
            var was = S.Current as Row; string at = was != null && Rows != null && Rows.Children.Contains(was) ? was.Say : null; double off = scroll.View.VerticalOffset;
            Left.Children.Clear(); Right.Children.Clear(); Rows = new RowList { Margin = new Thickness(0, 8, 0, 0) };
            Left.Children.Add(CarLook.Photo(A.P, car, 336, 189));
            if (car != null) { var n = Ui.Label(CarLook.Line(car), 13.5, Ui.Dim); n.Margin = new Thickness(2, 10, 0, 0); Left.Children.Add(n); if (car.Engine != "") { var e = Ui.Label(car.Engine, 13.5, Ui.Dim); e.Margin = new Thickness(2, 3, 0, 0); Left.Children.Add(e); } }
            Fill(); Right.Children.Add(Rows); S.Settle(); scroll.View.ScrollToVerticalOffset(off);
            if (at != null) foreach (var u in Rows.Children) { var r = u as Row; if (r != null && r.Say == at) { S.Put(r, S.ByKeys); return; } }
            if (S.Current == null || PresentationSource.FromVisual(S.Current) == null) S.PutFirst(Right);
        }
        // The two charts beside each other: the car as it is, and as it becomes. The game's curves lie some percent off the figures it shows (a car
        // of 700 PS has 803 at the top of its curve): drawn at the figures it shows.
        static double At(Car c, bool power)
        {
            double top = 0, shown = power ? c.Ps : c.Kgfm; for (int i = 0; i < c.At.Length; i++) top = Math.Max(top, power ? c.Torque[i] * c.At[i] / 716.2 : c.Torque[i]);
            return top > 0 && shown > 0 ? shown / top : 1;
        }
        public void Charts(Car a, double fa, Car b, double fb, string nameB)
        {
            if (a == null || b == null || a.At == null || b.At == null) return;
            var g = new Grid { Margin = new Thickness(0, 18, 0, 6) }; g.ColumnDefinitions.Add(new ColumnDefinition()); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(24) }); g.ColumnDefinitions.Add(new ColumnDefinition());
            for (int i = 0; i < 2; i++) { var c = new Curve(i == 0); c.Set(0, nameB == null ? "" : T.Get("cm.before"), a.At, a.Torque, fa * At(a, i == 0)); if (nameB != null) c.Set(1, nameB, b.At, b.Torque, fb * At(b, i == 0)); Grid.SetColumn(c, i * 2); g.Children.Add(c); }
            Right.Children.Add(g);
        }
        public WrapPanel Figures() { var w = new WrapPanel(); Right.Children.Add(w); return w; }
        public void Under(string text) { var t = Ui.Label(text, 12.5, Ui.Dim); t.Margin = new Thickness(2, 20, 0, 8); Left.Children.Add(t); }
    }

    static class CarStats
    {
        // Ready ones to begin with: the car, its new weight and power ("": as it is).
        static readonly string[][] Some = {
            new[] { "mx5_eu_89", "650", "" }, new[] { "prius_g_02", "", "500" }, new[] { "veyron_16_4_09", "1200", "" }, new[] { "_360_58", "", "200" },
            new[] { "typ2_t1_sambabus_62", "", "450" }, new[] { "stratos_73", "800", "350" }, new[] { "city_turbo2_83", "600", "250" }, new[] { "tank_car_03", "1500", "" } };
        public static void Show(Shell s, Action<string> shot)
        {
            Open(s); shot("car_edit"); var c = Shots.Find<CarCard>(s.Over, 1); if (c != null) { c.Press(); shot("car_edit_one"); } s.CloseAll();
        }
        static readonly string[] Fields = { "weight", "power", "torque", "rev_limit", "drag", "front_weight", "price", "final_drive", "gear_max_speed" };
        static readonly string[] Names = { "cs.weight", "cs.power", "cs.torque", "cs.revlimit", "cs.drag", "cs.frontw", "cs.price", "cs.finaldrive", "cs.gearmax" };
        public static void Open(Shell s)
        {
            var A = s.A; var m = new CarMod { S = s, M = new ModFile(A, "car-stats", "cars", true), Title = T.Get("mk.cars"), New = T.Get("cm.pick"), Every = T.Get("car.every"), Head = T.Get("mk.changed"), IdeasHead = T.Get("cm.ideas") };
            m.Ideas = delegate
            {
                var l = new List<CarCard>();
                foreach (var x in Some)
                {
                    var c = A.Cars.Of(x[0]); if (c == null || m.M.Has(x[0])) continue; string[] y = x; var says = new List<string>(); double kg = x[1] == "" ? c.Kg : CarMod.After(c.Kg, x[1]), ps = x[2] == "" ? c.Ps : CarMod.After(c.Ps, x[2]);
                    if (x[2] != "") says.Add(CarLook.Num(c.Ps) + " \u2192 " + CarLook.Num(ps) + " PS"); if (x[1] != "") says.Add(CarLook.Num(c.Kg) + " \u2192 " + CarLook.Num(kg) + " kg");
                    l.Add(new CarCard(A.P, new CarGrid.Item { C = c, Under = string.Join("  \u00b7  ", says.ToArray()) }, delegate { m.M.Set(y[0], "weight", y[1], false); m.M.Set(y[0], "power", y[2], false); m.Save(); m.Edit(y[0], delegate { s.CloseAll(); Open(s); }); }));
                }
                return l;
            };
            m.Card = delegate (string car)
            {
                var l = new List<string>(); for (int i = 0; i < Fields.Length; i++) { string v = m.M.Get(car, Fields[i]); if (v != "") l.Add(CarMod.Short(Names[i]) + " " + v); }
                var c = A.Cars.Of(car); return new CarGrid.Item { Row = car == "*" ? new[] { A.Cars.Of("copen_activetop_02"), A.Cars.Of("enzo_ferrari_02"), A.Cars.Of("mini_cooper_s_07") } : null, Under = l.Count == 0 ? T.Get("original") : string.Join("  ·  ", l.ToArray()), Corner = c != null && m.M.Get(car, "power") != "" ? CarLook.Num(CarMod.After(c.Ps, m.M.Get(car, "power"))) + " PS" : "" };
            };
            m.Edit = delegate (string car, Action again)
            {
                var c = A.Cars.Of(car); var w = new CarFile(s, c); Action<string, string> set = delegate (string f, string v) { m.M.Set(car, f, v, false); m.Save(); };
                w.Fill = delegate
                {
                    string kg = m.M.Get(car, "weight"), ps = m.M.Get(car, "power"), nm = m.M.Get(car, "torque");
                    if (c != null && c.Ps > 0)
                    {
                        double p1 = CarMod.After(c.Ps, ps), f = p1 / c.Ps, t1 = CarMod.After(c.Kgfm * f, nm), k1 = CarMod.After(c.Kg, kg); if (c.Kgfm > 0 && nm != "") { f = t1 / c.Kgfm; p1 = c.Ps * f; }
                        var g = w.Figures(); g.Children.Add(CarLook.Change(c.Ps, p1, "PS", CarMod.Short("cs.power"), false)); g.Children.Add(CarLook.Change(c.Kgfm, t1, "kgfm", CarMod.Short("cs.torque"), false)); g.Children.Add(CarLook.Change(c.Kg, k1, "kg", CarMod.Short("cs.weight"), true));
                        if (k1 > 0 && c.Kg > 0) g.Children.Add(CarLook.Change(c.Strength, p1 * 1000 / k1, "", T.Get("es.ppt"), false));
                        w.Charts(c, 1, c, f, Math.Abs(f - 1) < 0.001 ? null : T.Get("cm.after"));
                        w.Left.Children.Add(CarMod.LikeRow(A, k1 > 0 ? p1 * 1000 / k1 : 0, Math.Abs(f - 1) < 0.001 && k1 == c.Kg ? "" : car));
                    }
                    // three ways to begin, for whoever has no number in mind
                    var b = new Btn[] { new Btn(T.Get("cm.light"), Look2.Plain, delegate { set("weight", "x0.8"); w.Again(); }), new Btn(T.Get("cm.strong"), Look2.Plain, delegate { set("power", "x1.3"); w.Again(); }), new Btn(T.Get("original"), Look2.Plain, delegate { m.M.Remove(car); m.Save(); w.Again(); }) { Active = m.M.Has(car) } };
                    w.Rows.Add(T.Get("cm.quick"), null, new Buttons(b));
                    for (int i = 0; i < Fields.Length; i++)
                    {
                        string f = Fields[i]; double fig = c == null ? 0 : i == 0 ? c.Kg : i == 1 ? c.Ps : i == 2 ? c.Kgfm : i == 3 ? c.Rpm : i == 6 ? c.Price : 0;
                        w.Rows.Add(T.Get(Names[i]), null, CarMod.Typed(A, m.M.Get(car, f), fig > 0 ? fig.ToString("#,0.##", CultureInfo.CurrentCulture) : T.Get("original"), delegate (string v) { if (v == m.M.Get(car, f)) return; set(f, v); A.Later(w.Again); }, f == "power" ? 65535 : 0));
                    }
                };
                w.Open(m.NameOf(car), again);
            };
            m.Open();
        }
    }

    // A car with another car's engine: "engine" and "gearbox" are that car, "engine_sound" the car itself when it keeps its sound, "weight" in kg.
    static class EngineSwaps
    {
        public static void Show(Shell s, Action<string> shot)
        {
            Open(s); shot("swap"); var c = Shots.Find<CarCard>(s.Over, 0); if (c != null) { c.Press(); shot("swap_one"); } s.CloseAll();
            CarBook.Open(s, T.Get("es.whose"), delegate (Car x) { return x.Ps > 0; }, delegate { }, Engine); shot("swap_pick"); s.CloseAll();
        }
        // Small cars with big hearts, by the game's own names for them: the car, the engine.
        static readonly string[][] Some = {
            new[] { "_500_f_68", "enzo_ferrari_02" }, new[] { "mx5_eu_89", "_787b_91" }, new[] { "dmc12_stage2_04", "tesla_roadster_08" }, new[] { "_240zg_71", "r34_gtr_v2_nur_02" },
            new[] { "prius_g_02", "supra_rz_97" }, new[] { "midget2_d_type_98", "corvette_zr1_09" }, new[] { "kubelwagen_typ82_44", "ctr_87" }, new[] { "_2cv_typea_54", "f2007_07" } };
        public static void Open(Shell s)
        {
            var A = s.A; var m = new CarMod { S = s, M = new ModFile(A, "engine-swap", "cars", true), Title = T.Get("mk.engines"), New = T.Get("es.new"), Head = T.Get("es.yours"), IdeasHead = T.Get("es.ideas") };
            m.Card = delegate (string car)
            {
                string e = m.M.Get(car, "engine"), w = m.M.Get(car, "weight"); var c = A.Cars.Of(e != "" ? e : car);
                return new CarGrid.Item { Corner = c != null && c.Ps > 0 ? CarLook.Num(c.Ps) + " PS" : "", Under = e != "" ? string.Format(T.Get("es.with"), A.Cars.Name(e)) : CarMod.Short("cs.weight") + " " + w };
            };
            m.Edit = delegate (string car, Action again)
            {
                if (m.M.Get(car, "engine") != "" || m.M.Has(car)) Sheet(m, car, again);
                else CarBook.Open(s, T.Get("es.whose"), delegate (Car c) { return c.Label != car && c.Ps > 0; }, delegate (Car c) { Put(m, car, c.Label); again(); Sheet(m, car, again); }, Engine);
            };
            m.Ideas = delegate
            {
                var l = new List<CarCard>();
                foreach (var x in Some)
                {
                    var c = A.Cars.Of(x[0]); var e = A.Cars.Of(x[1]); if (c == null || e == null || m.M.Has(x[0])) continue; string[] y = x;
                    l.Add(new CarCard(A.P, new CarGrid.Item { C = c, Corner = CarLook.Num(e.Ps) + " PS", Under = string.Format(T.Get("es.with"), e.Full) }, delegate { Put(m, y[0], y[1]); Sheet(m, y[0], delegate { s.CloseAll(); Open(s); }); }));
                }
                return l;
            };
            m.Open();
        }
        static CarGrid.Item Engine(Car c) { return new CarGrid.Item { C = c, Corner = CarLook.Num(c.Ps) + " PS", Under = c.Engine }; }
        static void Put(CarMod m, string car, string engine) { m.M.Set(car, "engine", engine, true); m.M.Set(car, "gearbox", engine, true); m.Save(); }
        static void Sheet(CarMod m, string car, Action again)
        {
            var A = m.S.A; var a = A.Cars.Of(car); var w = new CarFile(m.S, a); Layer l = null;
            w.Fill = delegate
            {
                string engine = m.M.Get(car, "engine"), weight = m.M.Get(car, "weight"); var b = A.Cars.Of(engine) ?? a;
                if (engine != "") w.Under(T.Get("es.every"));      // (which car is it, then? issue 258)
                w.Under(T.Get("es.donor")); var d = new DockPanel(); var pic = CarLook.Photo(A.P, b, 124, 70); DockPanel.SetDock(pic, Dock.Left); d.Children.Add(pic);
                var t = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(14, 0, 0, 0) }; var n = Ui.Bold(engine == "" ? T.Get("original") : b != null ? b.Full : engine, 14, Ui.Text); n.TextWrapping = TextWrapping.Wrap; n.MaxHeight = 40; t.Children.Add(n); if (b != null) { var e = Ui.Label(b.Engine, 12.5, Ui.Dim); e.Margin = new Thickness(0, 3, 0, 0); t.Children.Add(e); } d.Children.Add(t); w.Left.Children.Add(d);
                w.Left.Children.Add(new Btn(T.Get("es.other"), Look2.Plain, delegate { CarBook.Open(m.S, T.Get("es.whose"), delegate (Car c) { return c.Label != car && c.Ps > 0; }, delegate (Car c) { bool box = engine == "" || m.M.Get(car, "gearbox") != ""; Put(m, car, c.Label); if (!box) { m.M.Set(car, "gearbox", "", true); m.Save(); } w.Again(); }, Engine); }) { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(0, 14, 0, 0) });
                if (a != null && b != null && a.Ps > 0)
                {
                    double kg = CarMod.After(a.Kg, weight); var g = w.Figures();
                    g.Children.Add(CarLook.Change(a.Ps, b.Ps, "PS", CarMod.Short("cs.power"), false)); g.Children.Add(CarLook.Change(a.Kgfm, b.Kgfm, "kgfm", CarMod.Short("cs.torque"), false)); g.Children.Add(CarLook.Change(a.Rpm, b.Rpm, "rpm", CarMod.Short("cs.revlimit"), false));
                    if (a.Kg > 0 && kg > 0) g.Children.Add(CarLook.Change(a.Strength, b.Ps * 1000 / kg, "", T.Get("es.ppt"), false));
                    w.Charts(a, 1, b, 1, T.Get("cm.after")); if (kg > 0) w.Left.Children.Add(CarMod.LikeRow(A, b.Ps * 1000 / kg, car));
                }
                if (engine != "")
                {
                    var box = new Segments(new[] { T.Get("es.sound.donor"), T.Get("es.sound.own") }, m.M.Get(car, "gearbox") != "" ? 0 : 1); box.Changed += delegate (int i) { m.M.Set(car, "gearbox", i == 0 ? engine : "", true); m.Save(); };
                    w.Rows.Add(T.Get("es.box"), null, box);
                    var seg = new Segments(new[] { T.Get("es.sound.donor"), T.Get("es.sound.own") }, m.M.Get(car, "engine_sound") == car ? 1 : 0); seg.Changed += delegate (int i) { m.M.Set(car, "engine_sound", i == 1 ? car : "", true); m.Save(); };
                    w.Rows.Add(T.Get("es.sound"), null, seg);
                }
                w.Rows.Add(T.Get("cs.weight"), null, CarMod.Typed(A, weight, a != null && a.Kg > 0 ? CarLook.Num(a.Kg) : T.Get("original"), delegate (string v) { if (v == m.M.Get(car, "weight")) return; m.M.Set(car, "weight", v, false); m.Save(); A.Later(w.Again); }));
                w.Rows.Add(T.Get("es.out"), null, new Buttons(new Btn(T.Get("b.remove"), Look2.Plain, delegate { m.M.Remove(car); m.Save(); m.S.Close(l); }) { Width = Ui.Col }));
            };
            w.Open(m.NameOf(car), again); l = m.S.TopLayer;
        }
    }

    // The cars that keep the game's own engine sound while the Sound mod is on. A sound has a number (car_specs.txt); cars with the same one go together.
    static class EngineSounds
    {
        public static void Show(Shell s, Action<string> shot) { Open(s); shot("sounds"); s.CloseAll(); }
        const string Key = "GT5_SOUND_ORIGINAL";
        public static SortedDictionary<int, bool> Chosen(string v)
        {
            var d = new SortedDictionary<int, bool>(); int n;
            foreach (string x in (v ?? "").Split(new[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries)) if (int.TryParse(x, NumberStyles.None, CultureInfo.InvariantCulture, out n) && n >= 1 && n <= 99999) d[n] = true;
            return d;
        }
        static int Of(Car c) { int n; return int.TryParse(c.Sound, NumberStyles.None, CultureInfo.InvariantCulture, out n) ? n : 0; }
        public static void Open(Shell s)
        {
            var A = s.A; Layer l = null; A.Cars.Want(); var on = Chosen(A.S.Get(Key)); Predicate<Car> has = delegate (Car c) { return Of(c) > 0; };
            if (!A.Cars.List().Exists(has)) { l = s.Sheet2(T.Get("mk.sounds"), A.Cars.None(s, delegate { s.Close(l); Open(s); }), 1048, 640, null); return; }
            CarBook b = null; Btn none = null; Action count = delegate { int n = A.Cars.List().FindAll(delegate (Car c) { return on.ContainsKey(Of(c)); }).Count; none.Words = n == 0 ? T.Get("so.none") : string.Format(T.Get("so.back"), n); none.Active = n > 0; };
            Action keep = delegate { var x = new List<string>(); foreach (int i in on.Keys) x.Add(i.ToString(CultureInfo.InvariantCulture)); A.S.Set(Key, string.Join(",", x.ToArray())); A.Save(); b.Fill(false); count(); };
            none = new Btn("", Look2.Plain, delegate { on.Clear(); keep(); }) { Margin = new Thickness(12, 0, 0, 0) };
            b = new CarBook(A, delegate (Car c) { return Of(c) > 0; }, none); b.Made = delegate (Car c) { return new CarGrid.Item { C = c, Tick = on.ContainsKey(Of(c)), Under = c.Engine }; }; b.Fill(true); count();
            b.Grid.Pick += delegate (CarGrid.Item x) { int k = Of(x.C); if (!on.Remove(k)) on[k] = true; keep(); };
            l = s.Sheet2(T.Get("mk.sounds"), b, 1048, 640, null); s.Put(b.Grid, s.ByKeys);
        }
    }

    // The mark of the keys and the pad while a window is written anew: it stays in the same place of it, and is on the first one when it
    // was nowhere.
    static class Kept
    {
        public static int Of(Shell s, FrameworkElement place) { var l = new List<Stop>(); Ui.Stops(place, l); return s.Current == null ? -1 : l.IndexOf(s.Current); }
        public static void Back(Shell s, FrameworkElement place, int at)
        {
            if (at < 0 && s.Current != null && PresentationSource.FromVisual(s.Current) != null) return;
            if (at <= 0) { s.PutFirst(place); return; } var l = new List<Stop>(); Ui.Stops(place, l); if (l.Count > 0) s.Put(l[Math.Min(at, l.Count - 1)], s.ByKeys);
        }
    }
    // The event editor's window is in EventHome.cs.
    static partial class EventChanges
    {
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
