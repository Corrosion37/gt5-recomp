// Seasonal Events: this week's on top, the others under it, each with its first track and its prize car; a click opens one: its races, what is
// won, the best laps, the opponents. GT5\scripts\seasonal.py has the packs, puts them in the game and keeps the results.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;

namespace Gt5Launcher
{
    class Seasonal
    {
        readonly Shell s; readonly Hub A; readonly StackPanel p = new StackPanel { Margin = new Thickness(4, 0, 12, 20) }; Layer l; bool closed;
        List<Dictionary<string, object>> packs = new List<Dictionary<string, object>>(), results = new List<Dictionary<string, object>>(); string week = "", until = ""; Action one;
        Seasonal(Shell s) { this.s = s; A = s.A; }
        public static void Open(Shell s) { new Seasonal(s).Go(); }
        public static void Show(Shell s, Action<string> shot) { var x = new Seasonal(s); x.Go(); Shots.Wait(400, delegate { return false; }); shot("seasonal"); if (x.packs.Count > 0) { x.Pack(x.week); shot("seasonal_one"); } s.CloseAll(); }

        void Go()
        {
            A.Cars.Want(); l = s.Sheet2(T.Get("mk.seasonal"), new Scroll(p), 1048, 640, delegate { closed = true; }); Action come = delegate { if (packs.Count > 0) Fill(); };
            p.Loaded += delegate { A.Cars.Changed -= come; A.Cars.Changed += come; }; p.Unloaded += delegate { A.Cars.Changed -= come; }; Read();
        }
        void Read()
        {
            A.Saves.Ask("seasonal.py", new[] { "list" }, delegate (Answer a)
            {
                if (closed) return; if (!a.Ok) { if (a.Why != "look") { p.Children.Clear(); p.Children.Add(new Nothing(SaveWork.Line(a), null)); } return; }
                packs = ModTools.Rows(a.R, "packs"); week = ModTools.Str(a.R, "this_week"); until = ModTools.Str(a.R, "until");
                packs.Sort(delegate (Dictionary<string, object> x, Dictionary<string, object> y) { int n = (Id(x) == week ? 0 : 1) - (Id(y) == week ? 0 : 1); return n != 0 ? n : string.Compare(Title(x), Title(y), StringComparison.CurrentCultureIgnoreCase); });
                A.Saves.Ask("seasonal.py", new[] { "results" }, delegate (Answer b) { if (closed) return; if (b.Ok) results = ModTools.Rows(b.R, "packs"); Fill(); if (one != null) one(); });
            });
        }
        static string Id(Dictionary<string, object> x) { return ModTools.Str(x, "id"); }
        // The restriction the original had in its name ("420PP ...") says nothing on 1.00: the rules under the name say what counts.
        static string Title(Dictionary<string, object> x) { return ModTools.Str(x, "title"); }
        static Dictionary<string, object> Of(List<Dictionary<string, object>> l, string id, string key) { return l.Find(delegate (Dictionary<string, object> r) { return ModTools.Str(r, key) == id; }) ?? new Dictionary<string, object>(); }
        static int Won(Dictionary<string, object> r) { int n = 0; foreach (var x in ModTools.Rows(r, "races")) if (ModTools.True(x, "won")) n++; return n; }
        static string Races(int n) { return string.Format(T.Get(n == 1 ? "sea.race" : "rr.races"), n); }
        static string Rules(Dictionary<string, object> x)
        {
            var o = new List<string> { Races(ModTools.Rows(x, "list").Count) }; var r = Js.Sub(x, "rules") ?? new Dictionary<string, object>(); int most = Js.Int(r, "max_power", 0), pp = Js.Int(r, "max_pp", 0), from = Js.Int(r, "year_from", 0), to = Js.Int(r, "year_to", 0);
            if (most > 0) o.Add(string.Format(T.Get("sea.upto"), CarLook.Num(most) + " PS")); else if (pp > 0) o.Add(string.Format(T.Get("sea.upto"), pp + " PP"));
            if (ModTools.Str(r, "drive") != "") o.Add(ModTools.Str(r, "drive")); if (from > 0 && to > 0) o.Add(from + " \u2013 " + to); else if (from > 0) o.Add(string.Format(T.Get("sea.since"), from)); else if (to > 0) o.Add(string.Format(T.Get("sea.until"), to));
            return string.Join("  \u00b7  ", o.ToArray());
        }
        static string Track(Dictionary<string, object> x) { var r = ModTools.Rows(x, "list"); return r.Count == 0 ? "" : ModTools.Str(r[0], "track"); }
        // The car that stands for a pack: its prize, or the first opponent.
        Car Face(Dictionary<string, object> x) { var c = A.Cars.Of(ModTools.Str(x, "prize_car")); if (c != null) return c; foreach (string k in Js.Strings(x, "cars")) if ((c = A.Cars.Of(k)) != null) return c; return null; }

        void Fill()
        {
            int mark = Kept.Of(s, p); p.Children.Clear(); if (packs.Count == 0) { p.Children.Add(new Nothing(T.Get("sea.none"), null)); s.Settle(); return; }
            var now = Of(packs, week, "id"); if (now.Count == 0) now = packs[0]; p.Children.Add(Hero(now));
            var h = CarCard.Head(T.Get("sea.more")); h.Margin = new Thickness(0, 24, 0, 14); p.Children.Add(h); var w = new WrapPanel(); p.Children.Add(w);
            foreach (var x in packs)
            {
                if (x == now) continue; string id = Id(x); var r = Of(results, id, "pack"); int n = ModTools.Rows(x, "list").Count, won = Won(r); bool inside = ModTools.True(r, "in_game");
                w.Children.Add(new CarCard(A.P, new CarGrid.Item { C = Face(x), Track = Track(x), Name = Title(x), Corner = n > 0 && won == n ? T.Get("sea.won") : inside || won > 0 ? won + " / " + n : "", Under = Rules(x) }, delegate { Pack(id); }));
            }
            s.Settle(); Kept.Back(s, p, mark);
        }
        // This week's: wide, with its name on the picture and what to do with it.
        FrameworkElement Hero(Dictionary<string, object> x)
        {
            const double H = 232; string id = Id(x); var r = Of(results, id, "pack"); bool inside = ModTools.True(r, "in_game"); int n = ModTools.Rows(x, "list").Count; var g = new Grid { Height = H, HorizontalAlignment = HorizontalAlignment.Stretch };
            var b = new Border { CornerRadius = new CornerRadius(8), Background = CarLook.Floor }; var photo = GamePics.Photo(A.P, Track(x)); if (photo != null) b.Background = new ImageBrush(photo) { Stretch = Stretch.UniformToFill }; g.Children.Add(b);
            var shade = new LinearGradientBrush(Color.FromArgb(235, 12, 14, 18), Color.FromArgb(70, 12, 14, 18), 0); g.Children.Add(new Border { CornerRadius = new CornerRadius(8), Background = shade });
            var car = Face(x); var pic = car == null ? null : GamePics.Car(A.P, car.Label);
            if (pic != null) { var i = new Image { Source = pic, Stretch = Stretch.Uniform, Width = 430, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(0, 0, 10, -6), IsHitTestVisible = false }; RenderOptions.SetBitmapScalingMode(i, BitmapScalingMode.HighQuality); g.Children.Add(i); }
            var t = new StackPanel { Margin = new Thickness(26, 24, 0, 0), HorizontalAlignment = HorizontalAlignment.Left, Width = 520 }; string left = ""; DateTime end; if (DateTime.TryParseExact(until, "yyyy-MM-dd", CultureInfo.InvariantCulture, DateTimeStyles.None, out end)) { int days = (int)(end - DateTime.Today).TotalDays; if (days > 0) left = days == 1 ? T.Get("sea.last") : string.Format(T.Get("sea.days"), days); }
            t.Children.Add(Ui.Label(T.Get("sea.now") + (left == "" ? "" : "  \u00b7  " + left), 13.5, Ui.Dim)); var name = Ui.Bold(Title(x), 27, Ui.Text); name.TextWrapping = TextWrapping.Wrap; name.Margin = new Thickness(0, 6, 0, 6); t.Children.Add(name);
            t.Children.Add(Ui.Label(Rules(x), 14, Ui.Text)); if (A.Cars.Of(ModTools.Str(x, "prize_car")) != null) { var c = Ui.Label(string.Format(T.Get("sea.car"), car.Full), 14, Ui.Dim); c.Margin = new Thickness(0, 4, 0, 0); t.Children.Add(c); } g.Children.Add(t);
            var foot = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Bottom, HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(26, 0, 0, 22) }; g.Children.Add(foot);
            foot.Children.Add(inside ? new Btn(T.Get("sea.open"), Look2.Main, delegate { Pack(id); }) : new Btn(T.Get("sea.put"), Look2.Main, delegate { Do("install", id); Pack(id); }));
            if (!inside) foot.Children.Add(new Btn(T.Get("sea.look"), Look2.Plain, delegate { Pack(id); }) { Margin = new Thickness(10, 0, 0, 0) }); else { var y = Ui.Label(Won(r) + " / " + n + "  " + T.Get("sea.won"), 14, Ui.Text); y.Margin = new Thickness(18, 0, 0, 0); foot.Children.Add(y); }
            return g;
        }

        // -- one event --
        void Pack(string id)
        {
            var body = new DockPanel(); Layer k = null; Action fill = delegate
            {
                var x = Of(packs, id, "id"); var r = Of(results, id, "pack"); bool inside = ModTools.True(r, "in_game"), page = ModTools.True(r, "page"), all = ModTools.True(r, "all_won"), given = ModTools.True(r, "claimed"); int mark = Kept.Of(s, body); body.Children.Clear();
                var left = new StackPanel { Width = 330, Margin = new Thickness(4, 0, 26, 0) }; DockPanel.SetDock(left, Dock.Left); body.Children.Add(left); var prize = A.Cars.Of(ModTools.Str(x, "prize_car")); var face = Face(x);
                left.Children.Add(CarLook.Photo(A.P, face, 330, 186)); var n = Ui.Bold(prize != null ? prize.Full : face != null ? face.Full : "", 16, Ui.Text); n.TextWrapping = TextWrapping.Wrap; n.Margin = new Thickness(2, 12, 0, 2); left.Children.Add(n);
                left.Children.Add(Dim(T.Get(prize == null ? "sea.meet" : given ? "sea.got" : "sea.winall"))); var rules = Ui.Label(Rules(x), 13.5, Ui.Text); rules.TextWrapping = TextWrapping.Wrap; rules.Margin = new Thickness(2, 16, 0, 0); left.Children.Add(rules);
                var foot = new WrapPanel { Margin = new Thickness(0, 22, 0, 0) }; left.Children.Add(foot);
                if (!inside) foot.Children.Add(new Btn(T.Get("sea.put"), Look2.Main, delegate { Do("install", id); }));
                else
                {
                    if (prize != null && !page && all && !given) foot.Children.Add(new Btn(T.Get("cr.take"), Look2.Main, delegate { A.Saves.Change("seasonal.py", new[] { "claim", id }, delegate (Answer a) { A.Say(T.Get("sea.gift")); Read(); }, null); }) { Margin = new Thickness(0, 0, 10, 0) });
                    else if (!all && A.Game.State == GameState.Idle) foot.Children.Add(new Btn(T.Get("play"), Look2.Main, delegate { s.CloseAll(); A.ShowPlay(); A.Game.Play(); }) { Margin = new Thickness(0, 0, 10, 0) });
                    foot.Children.Add(new Btn(T.Get("sea.out"), Look2.Plain, delegate { Do("remove", id); }));
                }
                if (inside) { var where = Dim(T.Get(page ? "sea.onpage" : "sea.inaspec")); where.Margin = new Thickness(2, 14, 0, 0); left.Children.Add(where); }
                var q = new StackPanel { Margin = new Thickness(0, 0, 12, 12) }; body.Children.Add(new Scroll(q)); var done = ModTools.Rows(r, "races"); int at = 0;
                foreach (var race in ModTools.Rows(x, "list")) { q.Children.Add(Race(id, race, at < done.Count ? done[at] : null, at + 1, inside && !page)); at++; }
                var cars = new List<Car>(); foreach (string c in Js.Strings(x, "cars")) { var y = A.Cars.Of(c); if (y != null) cars.Add(y); }
                if (cars.Count > 0)
                {
                    var h = CarCard.Head(T.Get("sea.meet")); h.Margin = new Thickness(0, 14, 0, 12); q.Children.Add(h); var w = new WrapPanel(); q.Children.Add(w);
                    foreach (var c in cars) { var y = new StackPanel { Width = 146, Margin = new Thickness(0, 0, 10, 12) }; y.Children.Add(CarLook.Photo(A.P, c, 146, 82)); var m = Ui.Label(c.Name, 12.5, Ui.Dim); m.ToolTip = c.Name; m.Margin = new Thickness(2, 5, 0, 0); y.Children.Add(m); w.Children.Add(y); }
                }
                s.Settle(); Kept.Back(s, body, mark);
            };
            fill(); one = fill; k = s.Sheet2(Title(Of(packs, id, "id")), body, 1048, 640, delegate { one = null; });
        }
        static TextBlock Dim(string t) { var x = Ui.Label(t, 13, Ui.Dim); x.TextWrapping = TextWrapping.Wrap; x.Margin = new Thickness(2, 0, 0, 0); return x; }
        FrameworkElement Race(string id, Dictionary<string, object> race, Dictionary<string, object> done, int n, bool mark)
        {
            bool won = done != null && ModTools.True(done, "won"); long ms = done == null ? 0 : Js.Int(done, "best_lap_ms", 0); var d = new DockPanel { Height = 78, Margin = new Thickness(0, 0, 0, 12) }; var pic = RaceLook.Scene(A.P, ModTools.Str(race, "track"), null, 138, 78); pic.Margin = new Thickness(0, 0, 18, 0); DockPanel.SetDock(pic, Dock.Left); d.Children.Add(pic);
            if (mark)       // (the save says it where it can; a race it can't tell is ticked by hand)
            {
                var v = new OnOff(won, T.Get("sea.won"), T.Get("sea.notwon")) { VerticalAlignment = VerticalAlignment.Center }; v.S.Changed += delegate (bool on) { A.Saves.Ask("seasonal.py", new[] { "mark", id, n.ToString(CultureInfo.InvariantCulture), on ? "won" : "clear" }, delegate (Answer a) { if (!closed) Read(); }); };
                v.Width = 170; var h = new Held(v) { Margin = new Thickness(12, 0, 0, 0) }; DockPanel.SetDock(h, Dock.Right); d.Children.Add(h);
            }
            else if (won) { var y = Ui.Bold(T.Get("sea.won"), 14, Ui.Text); y.VerticalAlignment = VerticalAlignment.Center; DockPanel.SetDock(y, Dock.Right); d.Children.Add(y); }
            var t = new StackPanel { VerticalAlignment = VerticalAlignment.Center }; string name = ModTools.Str(race, "name"); var m = Ui.Bold(name, 15, Ui.Text); m.ToolTip = name; t.Children.Add(m); var o = new List<string>(); int min = Js.Int(race, "minutes", 0), money = Js.Int(race, "prize", 0);
            o.Add(min > 0 ? string.Format(T.Get("sea.minutes"), min) : CareerRaces.Laps(race)); if (ModTools.True(race, "reverse")) o.Add(T.Get("sea.reverse")); if (ModTools.True(race, "rain")) o.Add(T.Get("sea.rain")); if (money > 0) o.Add(CarLook.Num(money) + " Cr.");
            t.Children.Add(Dim(string.Join("  \u00b7  ", o.ToArray()))); if (ms > 0) t.Children.Add(Dim(string.Format(T.Get("sea.best"), RaceLook.Time(ms)))); d.Children.Add(t); return d;
        }
        void Do(string what, string id)
        {
            if (!A.Look && !A.Free()) return;
            A.Saves.Ask("seasonal.py", new[] { what, id }, delegate (Answer a)
            {
                if (a.Ok) RaceMaker.Switches(A, a.R); else if (a.Why != "look") A.Say(Js.Why(a.R, "", ""));
                if (!closed) Read();
            });
        }
    }
}
