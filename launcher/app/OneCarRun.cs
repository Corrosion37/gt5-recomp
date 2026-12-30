// One-car run: ten races, each against a stronger field, with one car of the garage; the first race not won ends it, all ten won bring a
// stronger car. GT5\scripts\career_race.py makes the races and reads how far each run went.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;

namespace Gt5Launcher
{
    static class OneCarRun
    {
        public static void Show(Shell s, Action<string> shot) { Open(s); Shots.Wait(300, delegate { return false; }); shot("run"); s.CloseAll(); var p = new StackPanel(); s.Sheet2(T.Get("cr.run"), p, 1048, 640, null); p.Children.Add(Empty(s, null)); s.Settle(); shot("run_none"); s.CloseAll(); GarageBook.Open(s, delegate { }); Shots.Wait(300, delegate { return false; }); shot("garage_pick"); s.CloseAll(); }
        public static void Open(Shell s)
        {
            var A = s.A; Layer l = null; A.Cars.Want(); string lang = T.Lang;
            if (A.Cars.List().Count == 0) { l = s.Sheet2(T.Get("cr.run"), A.Cars.None(s, delegate { s.Close(l); Open(s); }), 1048, 640, null); return; }
            var p = new StackPanel { Margin = new Thickness(4, 0, 12, 12) }; Dictionary<string, object> last = null; Action<Answer> show = null;
            show = delegate (Answer a)
            {
                if (a != null) last = a.R; if (last == null) return; int mark = Kept.Of(s, p); p.Children.Clear();
                if (!ModTools.True(last, "there")) { p.Children.Add(Empty(s, show)); s.Settle(); s.PutFirst(p); return; }
                bool on = ModTools.True(last, "on"), done = ModTools.True(last, "done"), given = ModTools.True(last, "given"); int next = Js.Int(last, "next", 1), limit = Js.Int(last, "limit", 0); var races = ModTools.Rows(last, "races"); var car = A.Cars.Of(ModTools.Str(last, "car")); var prize = A.Cars.Of(ModTools.Str(last, "prize"));
                Dictionary<string, object> now = null; foreach (var r in races) if (Js.Int(r, "n", 0) == next) now = r;
                // The car, the race that is next and the car at the end of it.
                var d = new DockPanel { Height = 236 }; var left = new Grid { Width = 392, Margin = new Thickness(0, 0, 28, 0) }; DockPanel.SetDock(left, Dock.Left); d.Children.Add(left); left.Children.Add(CarLook.Photo(A.P, car, 392, 236));
                var c = Ui.Bold(car == null ? ModTools.Str(last, "name") : car.Full, 13.5, Ui.Text); c.ToolTip = c.Text; c.VerticalAlignment = VerticalAlignment.Bottom; c.Margin = new Thickness(14, 0, 14, 12); left.Children.Add(c);
                var g = new Grid(); d.Children.Add(g); var t = new StackPanel(); g.Children.Add(t);
                t.Children.Add(Ui.Label(string.Format(T.Get("cr.raceof"), next, races.Count), 13, Ui.Dim)); t.Children.Add(Ui.Bold(now == null ? "" : ModTools.Str(now, "track"), 24, Ui.Text)); t.Children.Add(Row(races, next));
                var w = new WrapPanel { Margin = new Thickness(0, 16, 0, 0) }; if (now != null) { w.Children.Add(CarLook.Figure(Js.Int(now, "laps", 0).ToString(), "", T.Get("rm.laps"))); int field = Js.Int(now, "field", 0); if (field > 0) w.Children.Add(CarLook.Figure(field.ToString(), "%", T.Get("cr.field"))); w.Children.Add(CarLook.Figure(CarLook.Num(Js.Int(now, "prize", 0)), "Cr.", T.Get("cr.prize"))); }
                t.Children.Add(w); var foot = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Bottom, Height = 34 }; g.Children.Add(foot);
                Action pick = delegate { GarageBook.Open(s, delegate (int id) { CareerRaces.Ask(A, show, "run", "new", "--car", id.ToString(CultureInfo.InvariantCulture), "--lang", lang); }); };
                bool take = done && prize != null && !given;
                if (take) foot.Children.Add(new Btn(T.Get("cr.take"), Look2.Main, delegate { CareerRaces.Change(A, delegate (Answer b) { if (b == null) return; A.Say(T.Get("sea.gift")); show(b); }, "run", "claim", "--lang", lang); }) { Margin = new Thickness(0, 0, 10, 0) });
                else if (on && A.Game.State == GameState.Idle) foot.Children.Add(new Btn(T.Get("play"), Look2.Main, delegate { s.CloseAll(); A.ShowPlay(); A.Game.Play(); }) { Margin = new Thickness(0, 0, 10, 0) });
                foot.Children.Add(new Btn(T.Get("cr.other"), Look2.Plain, delegate { if (next > 1) s.Ask(T.Get("cr.newrun"), T.Get("cr.newrun.t"), T.Get("cr.choose"), T.Get("b.cancel"), pick, null); else pick(); }));
                p.Children.Add(d); RaceLook.InGame(s, p, "run", on, show);

                var h = CarCard.Head(T.Get("cr.ten")); h.Margin = new Thickness(0, 22, 0, 12); p.Children.Add(h); var all = new WrapPanel { Margin = new Thickness(0, 0, -12, 0) }; p.Children.Add(all);
                foreach (var r in races) all.Children.Add(Card(A.P, r, Js.Int(r, "n", 0) == next));
                var ends = new WrapPanel { Margin = new Thickness(0, 10, 0, 0) }; p.Children.Add(ends);
                if (prize != null) ends.Children.Add(End(A.P, prize, T.Get("cr.atend"), prize.Full, given ? T.Get("cr.yours") : CarLook.Line(prize)));
                foreach (var b in ModTools.Rows(last, "best")) { var bc = A.Cars.Of(ModTools.Str(b, "car")); ends.Children.Add(End(A.P, bc, T.Get("cr.best"), bc == null ? ModTools.Str(b, "name") : bc.Full, string.Format(T.Get("cr.wins"), Js.Int(b, "wins", 0), races.Count))); break; }
                s.Settle(); Kept.Back(s, p, mark);
            };
            l = s.Sheet2(T.Get("cr.run"), new Scroll(p), 1048, 640, null); CareerRaces.Ask(A, show, "run", "show", "--lang", lang);
        }
        // How far the run is: a mark for each race.
        static FrameworkElement Row(List<Dictionary<string, object>> races, int next)
        {
            var p = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 12, 0, 0) };
            foreach (var r in races) { bool won = ModTools.True(r, "won"), now = Js.Int(r, "n", 0) == next; p.Children.Add(new Border { Width = 40, Height = 6, CornerRadius = new CornerRadius(3), Margin = new Thickness(0, 0, 5, 0), Background = won ? Ui.Text : now ? Ui.Red : Ui.Hot }); } return p;
        }
        static FrameworkElement Card(Paths p, Dictionary<string, object> r, bool now)
        {
            const double W = 184; bool won = ModTools.True(r, "won"); var g = new Grid { Height = 84 }; var pic = RaceLook.Scene(p, ModTools.Str(r, "track_label"), null, W, 84); pic.Opacity = won || now ? 1 : 0.55; g.Children.Add(pic); var n = Ui.Bold(Js.Int(r, "n", 0).ToString(), 15, Ui.Text); n.VerticalAlignment = VerticalAlignment.Top; n.Margin = new Thickness(11, 8, 0, 0); g.Children.Add(n);
            if (won) g.Children.Add(new Border { Width = 24, Height = 24, CornerRadius = new CornerRadius(12), Background = Ui.Red, Child = Ui.Icon(Ui.Tick, Ui.Text, 1.8), HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(9) });
            if (now) g.Children.Add(new Border { CornerRadius = new CornerRadius(8), BorderThickness = new Thickness(2), BorderBrush = Ui.Red });
            var t = new StackPanel { Width = W, Margin = new Thickness(0, 0, 12, 14) }; t.Children.Add(g); var a = Ui.Label(ModTools.Str(r, "track"), 13, won || now ? Ui.Text : Ui.Dim); a.ToolTip = a.Text; a.Margin = new Thickness(2, 6, 0, 0); t.Children.Add(a);
            var b = Ui.Label(CareerRaces.Laps(r) + "  \u00b7  " + CarLook.Num(Js.Int(r, "prize", 0)) + " Cr.", 12, Ui.Dim); b.Margin = new Thickness(2, 1, 0, 0); t.Children.Add(b); return t;
        }
        static FrameworkElement End(Paths p, Car car, string head, string name, string under)
        {
            var d = new DockPanel { Width = 480, Margin = new Thickness(0, 0, 10, 0) }; var pic = CarLook.Photo(p, car, 170, 96); pic.Margin = new Thickness(0, 0, 16, 0); DockPanel.SetDock(pic, Dock.Left); d.Children.Add(pic); var t = new StackPanel { VerticalAlignment = VerticalAlignment.Center }; d.Children.Add(t);
            t.Children.Add(Ui.Label(head, 12.5, Ui.Dim)); var n = Ui.Bold(name, 14.5, Ui.Text); n.TextWrapping = TextWrapping.Wrap; n.Margin = new Thickness(0, 2, 0, 2); t.Children.Add(n); t.Children.Add(Ui.Label(under, 12.5, Ui.Dim)); return d;
        }
        // No run yet: what it is, and the one thing to do.
        static FrameworkElement Empty(Shell s, Action<Answer> show)
        {
            var A = s.A; var q = new StackPanel { Width = 560, HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 30, 0, 0) }; q.Children.Add(CarLook.Row(A.P, new[] { A.Cars.Of("roadster_89"), A.Cars.Of("supra_rz_97"), A.Cars.Of("ford_gt_06") }, 560, 200));
            var n = Ui.Bold(T.Get("cr.run.t"), 20, Ui.Text); n.TextWrapping = TextWrapping.Wrap; n.Margin = new Thickness(0, 26, 0, 8); q.Children.Add(n); var u = Ui.Label(T.Get("cr.run.u"), 14.5, Ui.Dim); u.TextWrapping = TextWrapping.Wrap; q.Children.Add(u);
            q.Children.Add(new Btn(T.Get("cr.pick"), Look2.Main, delegate { GarageBook.Open(s, delegate (int id) { CareerRaces.Ask(A, show, "run", "new", "--car", id.ToString(CultureInfo.InvariantCulture), "--lang", T.Lang); }); }) { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(0, 24, 0, 0) }); return q;
        }
    }

    // The cars of the player's garage, as photos in their own colours; a click takes one.
    static class GarageBook
    {
        public static void Open(Shell s, Action<int> pick)
        {
            var A = s.A; var d = new DockPanel(); Layer l = null; string looked = ""; var cars = new List<CarGrid.Item>(); var g = new CarGrid(A.P); var find = new Field("", T.Get("search"), 60) { Margin = new Thickness(4, 0, 12, 14) }; DockPanel.SetDock(find, Dock.Top); d.Children.Add(find); d.Children.Add(g);
            Action fill = delegate { string[] w = BigList.Plain(looked).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries); g.Set(cars.FindAll(delegate (CarGrid.Item x) { string t = BigList.Plain(x.Name + " " + x.Under + (x.C == null ? "" : " " + x.C.Maker + " " + x.C.Drive)); foreach (string q in w) if (t.IndexOf(q, StringComparison.Ordinal) < 0) return false; return true; }), true); };
            find.Typed += delegate (string t) { looked = t; fill(); }; g.Pick += delegate (CarGrid.Item x) { s.Close(l); pick((int)x.Tag); }; l = s.Sheet2(T.Get("cr.mine"), d, 1048, 640, null);
            A.Saves.Ask("save_edit.py", new[] { "garage" }, delegate (Answer a)
            {
                if (!a.Ok) { if (a.Why != "look") A.Say(SaveWork.Line(a)); s.Close(l); return; }
                foreach (var c in ModTools.Rows(a.R, "cars"))
                {
                    var car = A.Cars.By(Js.Int(c, "code", 0)); string name = ModTools.Str(c, "name"); if (name == "") name = ModTools.Str(c, "name_jp"); int ps = Js.Int(c, "power", 0), kg = Js.Int(c, "mass", 0), pp = Js.Int(c, "pp", 0); if (car != null && ps == 0) ps = (int)car.Ps; if (car != null && kg == 0) kg = (int)car.Kg;
                    cars.Add(new CarGrid.Item { C = car, Colour = Js.Int(c, "colour", -1), Name = car != null ? car.Full : name, Under = (ps > 0 ? CarLook.Num(ps) + " PS" : "") + (kg > 0 ? "  \u00b7  " + CarLook.Num(kg) + " kg" : "") + (pp > 0 ? "  \u00b7  " + pp + " PP" : ""), Tag = Js.Int(c, "id", 0) });
                }
                cars.Sort(delegate (CarGrid.Item x, CarGrid.Item y) { return string.Compare(x.Name, y.Name, StringComparison.CurrentCultureIgnoreCase); }); fill(); s.Put(g, s.ByKeys);
            });
        }
    }
}
