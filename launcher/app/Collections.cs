// Collections: goals for the garage ("5 x Mini", "Every RX-7"), each with a prize. GT5\scripts\car_goals.py has the rules, counts the cars
// of the save and gives the prizes; a goal opens the list of the cars it means.
using System;
using System.Collections.Generic;
using System.Globalization;

namespace Gt5Launcher
{
    static class Collections
    {
        public static void Open(Shell s)
        {
            var A = s.A; var p = new RowList(); Action<Dictionary<string, object>> show = null;
            if (A.Cars.List().Count == 0) { A.Cars.Want(); s.Sheet2(T.Get("cg.title"), A.Cars.None(s), 860, 600, null); return; }
            show = delegate (Dictionary<string, object> r)
            {
                p.Children.Clear();
                foreach (var g0 in ModTools.Rows(r, "goals"))
                {
                    var g = g0; string id = ModTools.Str(g, "id"), name = Name(g); Value v; bool prize = ModTools.True(g, "done") && !ModTools.True(g, "given");
                    var cars = ModTools.Rows(g, "cars"); string far = string.Format(T.Get("cg.of"), Js.Int(g, "have", 0), Js.Int(g, "need", 0));
                    if (prize) v = new Buttons(new Btn(T.Get("sea.claim"), Look2.Main, delegate
                    {
                        A.Saves.Change("car_goals.py", new[] { "claim", id }, delegate (Answer a) { A.Say(T.Get(ModTools.Str(a.R, "gave") == "car" ? "sea.gift" : "cg.paid")); show(a.R); }, null);
                    }) { Width = Ui.Col });
                    else if (ModTools.True(g, "given")) v = new Word(T.Get("sea.got"));
                    else if (cars.Count > 0) v = new Goes(delegate { List(s, name, cars); }, far);
                    else v = new Word(far);
                    string car = ModTools.Str(g, "car_name");
                    p.Add(name, car != "" ? string.Format(T.Get("sea.car"), car) : Js.Money(Js.Int(g, "credits", 0)), v);
                }
                s.Settle();
            };
            s.Sheet2(T.Get("cg.title"), new Scroll(p), 860, 600, null);
            A.Saves.Ask("car_goals.py", new[] { "show" }, delegate (Answer a)
            {
                if (a.Ok) { show(a.R); return; }
                if (a.Why == "cars") A.Cars.Want();
                if (a.Why != "look") A.Say(a.Why == "cars" ? T.Get("car.none") : SaveWork.Line(a));
            });
        }

        static string Name(Dictionary<string, object> g)
        {
            string what = ModTools.Str(g, "what"), kind = ModTools.Str(g, "kind"), n = Js.Int(g, "need", 0).ToString(CultureInfo.InvariantCulture); bool all = ModTools.True(g, "all");
            if (kind == "any") return string.Format(T.Get("cg.any"), n);
            if (kind == "year")
            {
                var y = what.Split('-'); int from = int.Parse(y[0], CultureInfo.InvariantCulture), to = int.Parse(y[1], CultureInfo.InvariantCulture);
                if (all) return string.Format(T.Get("cg.year"), from);
                what = from == 0 ? string.Format(T.Get("cg.before"), to + 1) : string.Format(T.Get("cg.decade"), from, from % 100);
            }
            else if (kind == "country") what = T.Get("cg.c." + what);
            else if (kind == "light" || kind == "strong") what = string.Format(T.Get("cg." + kind), what);
            return all ? string.Format(T.Get("cg.all"), what) : n + " \u00d7 " + what;
        }

        static void List(Shell s, string title, List<Dictionary<string, object>> cars)
        {
            var t = new Table(); var l = new List<Line>();
            foreach (var c in cars) l.Add(new Line { Id = l.Count.ToString(CultureInfo.InvariantCulture), Name = ModTools.Str(c, "name"), Right = ModTools.True(c, "have") ? T.Get("cg.yours") : "", Plain = true });
            t.List.Set(l);
            s.Sheet2(title, t, 800, 560, null);
        }
    }
}
