// The PSP's cars (the game keeps them for Arcade Mode): into GT Mode as Special Car Coupons, once each, and which of them Arcade Mode has.
// GT5\scripts\psp_cars.py does the work on the save.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    class PspCars
    {
        readonly Shell S; readonly Grid place = new Grid(); bool closed;
        Table t; int fresh, idle; Btn all, arcade;                       // fresh: not moved yet, idle: not in Arcade Mode
        Hub A { get { return S.A; } }
        PspCars(Shell s) { S = s; }
        public static void Open(Shell s)
        {
            var w = new PspCars(s); s.A.Cars.Want();                    // (the numbers of the game's cars come with its list)
            s.Sheet2(T.Get("psp.title"), w.place, 1000, 620, delegate { w.closed = true; });
            w.Read();
        }
        // How many cars Arcade Mode takes: the game's 50, or what the player chose.
        int Most { get { int n; return int.TryParse(A.S.Get("GT5_PSP_CARS"), NumberStyles.None, CultureInfo.InvariantCulture, out n) && n > 0 ? n : 50; } }

        void Put(FrameworkElement e) { t = null; place.Children.Clear(); place.Children.Add(e); S.Settle(); S.PutFirst(place); }
        void Read()
        {
            if (place.Children.Count == 0) Put(new Nothing("...", null));
            A.Saves.Ask("psp_cars.py", new[] { "list" }, delegate (Answer a)
            {
                if (closed) return;
                if (!a.Ok) { Put(new Nothing(a.Why == "look" ? "" : SaveWork.Line(a), null)); return; }
                var l = ModTools.Rows(a.R, "cars");
                if (l.Count == 0) Put(new Nothing(T.Get("psp.none"), null));
                else if (!ModTools.True(a.R, "names")) Put(A.Cars.None(S));
                else Show(l);
            });
        }
        void Show(List<Dictionary<string, object>> cars)
        {
            var l = new List<Line>(); fresh = idle = 0;
            foreach (var c in cars)
            {
                string name = ModTools.Str(c, "name"), colour = ModTools.Str(c, "colour_name").Trim(); if (name == "") name = ModTools.Str(c, "name_jp");
                bool moved = ModTools.True(c, "moved"), used = ModTools.True(c, "arcade"), known = ModTools.True(c, "known");
                if (!moved && known) fresh++;
                if (!used) idle++;
                l.Add(new Line { Id = ModTools.Str(c, "car"), Name = name, More = PageMods.Under(CarsPart.Year(name, Js.Int(c, "year", 0)), colour), Tag = c, Stays = moved || !known,
                                 Right = PageMods.Under(moved ? T.Get("psp.in") : "", used ? T.Get("psp.arcade") : "") });
            }
            if (t == null) Make();
            t.List.EndSelecting(); t.List.Set(l); all.Active = fresh > 0; arcade.Active = idle > 0;
        }
        // The table, once: after a change it stays where it was.
        void Make()
        {
            var by = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(12, 0, 0, 0) }; var t = new Table(by); Btn go = null; bool was = true;
            Func<List<Line>> chosen = delegate { return t.List.Selected.Of(t.List.Lines); };
            Func<string> words = delegate { return T.Get("psp.move") + " (" + chosen().Count.ToString(CultureInfo.CurrentCulture) + ")"; };
            Action move = delegate { var x = chosen(); if (x.Count > 0) Move(x); };
            Action show = delegate
            {
                bool on = t.List.Selected.Shown;
                if (on != was)
                {
                    bool here = S.Current != null && by.IsAncestorOf(S.Current); was = on; by.Children.Clear();
                    if (on)
                    {
                        by.Children.Add(new Btn(T.Get("b.cancel"), Look2.Text, delegate { t.List.EndSelecting(); }) { Height = 38 });
                        by.Children.Add(new Btn(T.Get("sv.c.selall"), Look2.Plain, delegate { t.List.SelectAll(); }) { Height = 38, Margin = new Thickness(8, 0, 8, 0) });
                        by.Children.Add(go = new Btn("", Look2.Main, move) { Height = 38 });
                    }
                    else
                    {
                        by.Children.Add(arcade = new Btn(T.Get("psp.arcade.all"), Look2.Plain, delegate { Arcade("--all", true); }) { Height = 38, Margin = new Thickness(0, 0, 8, 0), Active = idle > 0 });
                        by.Children.Add(all = new Btn(T.Get("psp.all"), Look2.Main, delegate { Move(null, fresh); }) { Height = 38, Active = fresh > 0 });
                    }
                    if (here) S.Put(t.List, S.ByKeys);
                }
                if (on) { go.Words = words(); go.Active = chosen().Count > 0; }
            };
            t.List.Many = delegate
            {
                var m = new List<Entry>(); if (chosen().Count > 0) m.Add(new Entry(words(), move));
                m.Add(new Entry(T.Get("sv.c.selall"), delegate { t.List.SelectAll(); })); m.Add(new Entry(T.Get("b.cancel"), delegate { t.List.EndSelecting(); })); return m;
            };
            t.List.Menu = delegate (Line x)
            {
                var m = new List<Entry>(); bool used = ModTools.True((Dictionary<string, object>)x.Tag, "arcade");
                if (!x.Stays) m.Add(new Entry(T.Get("psp.move"), delegate { Move(new List<Line> { x }); }));
                m.Add(new Entry(T.Get(used ? "psp.arcade.off" : "psp.arcade.on"), delegate { Arcade(x.Id, !used); }));
                if (!x.Stays) m.Add(new Entry(T.Get("sv.c.select"), delegate { t.List.Flip(t.List.Shown.IndexOf(x)); }));
                return m;
            };
            t.List.Pick += delegate { t.List.OpenMenu(); };
            t.List.Not = delegate { S.Say(T.Get("sv.f.again")); };
            t.List.Chosen += show; show(); Put(t); this.t = t;
        }
        void Move(List<Line> some) { Move(some, some.Count); }
        // null: all that weren't moved yet.
        void Move(List<Line> some, int n)
        {
            string ask = n == 1 && some != null ? string.Format(T.Get("psp.sure1"), some[0].Name) : string.Format(T.Get("psp.sure"), n);
            S.Ask(ask, T.Get("psp.how"), T.Get("psp.go"), T.Get("b.cancel"), delegate
            {
                Change(some == null ? new[] { "move", "--all" } : new[] { "move", "--cars", string.Join(",", some.ConvertAll(delegate (Line x) { return x.Id; }).ToArray()) }, "psp.done", "count");
            }, null);
        }
        void Arcade(string which, bool on)
        {
            var l = new List<string> { "arcade" }; if (which == "--all") l.Add(which); else { l.Add("--cars"); l.Add(which); }
            if (!on) l.Add("--off");
            l.Add("--max"); l.Add(Most.ToString(CultureInfo.InvariantCulture));
            Change(l.ToArray(), "psp.arcade.done", "arcade");
        }
        void Change(string[] args, string say, string count)
        {
            A.Saves.Change("psp_cars.py", args, delegate (Answer a)
            {
                int left = Js.Int(a.R, "left", 0);
                S.Say(string.Format(T.Get(say), Js.Int(a.R, count, 0)) + (left > 0 ? " " + string.Format(T.Get("psp.left"), left) : ""));
                if (!closed) Read();
            }, delegate { if (!closed) Read(); });
        }
    }
}
