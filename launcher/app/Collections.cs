// Collections: goals for the garage ("5 x Mini", "Every RX-7"), each with a prize. GT5\scripts\car_goals.py has the rules, counts the cars
// of the save and gives the prizes; a goal opens on its cars: the player's own first, then the ones that are missing, with what they cost.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;

namespace Gt5Launcher
{
    static class Collections
    {
        public static void Show(Shell s, Action<string> shot)
        {
            Open(s); Shots.Wait(300, delegate { return false; }); shot("collections"); var c = Shots.Find<Goal>(s.Over, 3); if (c != null) { c.Press(); shot("collections_one"); } s.CloseAll();
        }
        static bool Ready(Dictionary<string, object> g) { return ModTools.True(g, "done") && !ModTools.True(g, "given"); }
        static double Far(Dictionary<string, object> g) { return Js.Int(g, "have", 0) / (double)Math.Max(1, Js.Int(g, "need", 1)); }
        static string Prize(Dictionary<string, object> g, Hub A) { var c = A.Cars.Of(ModTools.Str(g, "car")); string n = c != null ? c.Full : ModTools.Str(g, "car_name"); return n != "" ? n : CarLook.Num(Js.Int(g, "credits", 0)) + " Cr."; }

        public static void Open(Shell s)
        {
            var A = s.A; Layer l = null; A.Cars.Want(); if (A.Cars.List().Count == 0) { l = s.Sheet2(T.Get("cg.title"), A.Cars.None(s, delegate { s.Close(l); Open(s); }), 1048, 640, null); return; }
            var p = new StackPanel { Margin = new Thickness(4, 0, 12, 12) }; Action<Dictionary<string, object>> show = null;
            show = delegate (Dictionary<string, object> r)
            {
                int mark = Kept.Of(s, p); p.Children.Clear(); var all = new List<Dictionary<string, object>>(ModTools.Rows(r, "goals")); int done = 0; foreach (var g in all) if (ModTools.True(g, "done") || ModTools.True(g, "given")) done++;
                all.Sort(delegate (Dictionary<string, object> a, Dictionary<string, object> b) { int x = Ready(a) ? 0 : ModTools.True(a, "given") ? 2 : 1, y = Ready(b) ? 0 : ModTools.True(b, "given") ? 2 : 1; return x != y ? x - y : x == 1 ? Far(b).CompareTo(Far(a)) : 0; });
                var top = new DockPanel { Margin = new Thickness(0, 0, 0, 18) }; var h = CarCard.Head(string.Format(T.Get("cg.done"), done, all.Count)); DockPanel.SetDock(h, Dock.Left); h.Margin = new Thickness(0, 0, 20, 0); top.Children.Add(h); top.Children.Add(Rail(all.Count == 0 ? 0 : done / (double)all.Count, 6)); p.Children.Add(top);
                var w = new WrapPanel { Margin = new Thickness(0, 0, -14, 0) }; p.Children.Add(w); foreach (var g in all) { var g1 = g; w.Children.Add(new Goal(A, g, Name(g), delegate { One(s, g1, show); })); }
                s.Settle(); Kept.Back(s, p, mark);
            };
            l = s.Sheet2(T.Get("cg.title"), new Scroll(p), 1048, 640, null);
            A.Saves.Ask("car_goals.py", new[] { "show" }, delegate (Answer a)
            {
                if (a.Ok) { show(a.R); return; } if (a.Why == "look") return; p.Children.Clear(); p.Children.Add(a.Why == "cars" ? A.Cars.None(s, delegate { s.Close(l); Open(s); }) : new Nothing(SaveWork.Line(a), null)); s.Settle();
            });
        }
        // How far: a rail as wide as there is room.
        static FrameworkElement Rail(double part, double h)
        {
            var g = new Grid { Height = h, VerticalAlignment = VerticalAlignment.Center }; part = Math.Max(0, Math.Min(1, part)); g.Children.Add(new Border { CornerRadius = new CornerRadius(h / 2), Background = Ui.Hot });
            var two = new Grid(); two.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(part, GridUnitType.Star) }); two.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1 - part, GridUnitType.Star) }); if (part > 0) two.Children.Add(new Border { CornerRadius = new CornerRadius(h / 2), Background = part >= 1 ? Ui.Red : Ui.Text }); g.Children.Add(two); return g;
        }
        // The three cars that stand for a goal: the player's own first.
        static Car[] Faces(Hub A, Dictionary<string, object> g)
        {
            var mine = new List<Car>(); var rest = new List<Car>(); foreach (var c in ModTools.Rows(g, "cars")) { var x = A.Cars.Of(ModTools.Str(c, "label")); if (x == null || GamePics.Car(A.P, x.Label) == null) continue; (ModTools.True(c, "have") ? mine : rest).Add(x); if (mine.Count >= 3) break; }
            mine.AddRange(rest); if (mine.Count == 0) foreach (string k in new[] { "beat_91", "supra_rz_97", "_500_f_68" }) { var x = A.Cars.Of(k); if (x != null) mine.Add(x); } return mine.GetRange(0, Math.Min(3, mine.Count)).ToArray();
        }
        class Goal : Stop
        {
            readonly Border ring; const double W = 312, H = 118;
            public Goal(Hub A, Dictionary<string, object> g, string name, Action open)
            {
                bool given = ModTools.True(g, "given"), ready = Ready(g); string far = string.Format(T.Get("cg.of"), Js.Int(g, "have", 0), Js.Int(g, "need", 0)); Say = name + ", " + far; Cursor = System.Windows.Input.Cursors.Hand; Width = W; BorderThickness = new Thickness(0); Padding = new Thickness(0); Margin = new Thickness(0, 0, 14, 20); Click += open;
                var top = new Grid { Height = H }; var pic = CarLook.Row(A.P, Faces(A, g), W, H); if (given) pic.Opacity = 0.5; top.Children.Add(pic);
                if (given || ready) top.Children.Add(new Border { HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(10), Padding = new Thickness(9, 3, 9, 4), CornerRadius = new CornerRadius(5), Background = ready ? Ui.Red : Ui.Side, Child = Ui.Bold(T.Get(ready ? "cg.ready" : "sea.got"), 12.5, Ui.Text) });
                ring = new Border { CornerRadius = new CornerRadius(8), BorderThickness = new Thickness(2), IsHitTestVisible = false }; top.Children.Add(ring); var p = new StackPanel(); p.Children.Add(top);
                var line = new DockPanel { Margin = new Thickness(2, 9, 2, 7) }; var n = Ui.Label(far, 13, Ui.Dim); DockPanel.SetDock(n, Dock.Right); line.Children.Add(n); var t = Ui.Bold(name, 14.5, Ui.Text); t.ToolTip = name; line.Children.Add(t); p.Children.Add(line); p.Children.Add(Rail(Far(g), 4));
                var z = Ui.Label(Prize(g, A), 12.5, Ui.Dim); z.ToolTip = z.Text; z.Margin = new Thickness(2, 7, 2, 0); p.Children.Add(z); Child = p;
            }
            protected override void Look() { if (ring != null) ring.BorderBrush = mark ? Ui.Text : over ? Ui.Dim : Ui.None; }
        }
        // One goal: what it brings, and all its cars.
        static void One(Shell s, Dictionary<string, object> g, Action<Dictionary<string, object>> show)
        {
            var A = s.A; Layer l = null; string id = ModTools.Str(g, "id"); var d = new DockPanel(); var head = new DockPanel { Height = 112, Margin = new Thickness(4, 0, 12, 20) }; DockPanel.SetDock(head, Dock.Top); d.Children.Add(head);
            var prize = A.Cars.Of(ModTools.Str(g, "car")); if (prize != null) { var pic = CarLook.Photo(A.P, prize, 200, 112); pic.Margin = new Thickness(0, 0, 22, 0); DockPanel.SetDock(pic, Dock.Left); head.Children.Add(pic); }
            if (Ready(g))
            {
                var b = new Btn(T.Get(prize != null ? "cr.take" : "cg.take"), Look2.Main, delegate { A.Saves.Change("car_goals.py", new[] { "claim", id }, delegate (Answer a) { A.Say(T.Get(ModTools.Str(a.R, "gave") == "car" ? "sea.gift" : "cg.paid")); s.Close(l); show(a.R); }, null); }) { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(20, 0, 0, 0) };
                DockPanel.SetDock(b, Dock.Right); head.Children.Add(b);
            }
            var t = new StackPanel { VerticalAlignment = VerticalAlignment.Center }; head.Children.Add(t); t.Children.Add(Ui.Label(T.Get(ModTools.True(g, "given") ? "sea.got" : "cr.prize"), 13, Ui.Dim)); var n = Ui.Bold(Prize(g, A), 19, Ui.Text); n.ToolTip = n.Text; n.Margin = new Thickness(0, 2, 0, 12); t.Children.Add(n);
            var line = new DockPanel(); var far = Ui.Label(string.Format(T.Get("cg.of"), Js.Int(g, "have", 0), Js.Int(g, "need", 0)), 13.5, Ui.Text); far.Margin = new Thickness(14, 0, 0, 0); DockPanel.SetDock(far, Dock.Right); line.Children.Add(far); line.Children.Add(Rail(Far(g), 6)); t.Children.Add(line);
            var cars = new List<CarGrid.Item>();
            foreach (var c in ModTools.Rows(g, "cars"))
            {
                var x = A.Cars.Of(ModTools.Str(c, "label")); bool have = ModTools.True(c, "have"); cars.Add(new CarGrid.Item { C = x, Name = x == null ? ModTools.Str(c, "name") : x.Full, Corner = have ? T.Get("cg.yours") : "", Tag = have, Under = x == null ? "" : CarLook.Line(x) + (!have && x.Price > 0 ? "  \u00b7  " + CarLook.Num(x.Price) + " Cr." : "") });
            }
            cars.Sort(delegate (CarGrid.Item x, CarGrid.Item y) { return (bool)x.Tag != (bool)y.Tag ? ((bool)x.Tag ? -1 : 1) : string.Compare(x.Name, y.Name, StringComparison.CurrentCultureIgnoreCase); });
            var grid = new CarGrid(A.P); grid.Set(cars, true); if (cars.Count == 0) d.Children.Add(new Nothing(T.Get("cg.empty"), null)); else d.Children.Add(grid); l = s.Sheet2(Name(g), d, 1048, 640, null); s.Put(grid, s.ByKeys);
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
            else if (kind == "race") what = T.Get("cg.racecars");
            else if (kind == "light" || kind == "strong") what = string.Format(T.Get("cg." + kind), what);
            return all ? string.Format(T.Get("cg.all"), what) : n + " \u00d7 " + what;
        }
    }
}
