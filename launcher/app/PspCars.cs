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
        readonly Shell S; readonly Grid place = new Grid(); bool closed, arcade;       // arcade: the page that says what Arcade Mode has
        List<Dictionary<string, object>> cars; readonly Dictionary<string, bool> picked = new Dictionary<string, bool>(); CarGrid grid; Btn go; TextBlock count; Field find; string looked = "";
        Hub A { get { return S.A; } }
        PspCars(Shell s) { S = s; }
        public static void Open(Shell s)
        {
            var w = new PspCars(s); s.A.Cars.Want();                    // (the numbers of the game's cars come with its list)
            s.Sheet2(T.Get("psp.title"), w.place, 1048, 640, delegate { w.closed = true; });
            w.Read();
        }
        public static void Show(Shell s, Action<string> shot)
        {
            Open(s); Shots.Wait(300, delegate { return false; }); shot("psp"); var g = Shots.Find<Segments>(s.Over, 0); if (g != null) { g.On(NavKey.Right); shot("psp_arcade"); } s.CloseAll();
            var w = new PspCars(s); s.Sheet2(T.Get("psp.title"), w.place, 1048, 640, null); w.None(); shot("psp_none"); s.CloseAll();
        }
        // How many cars Arcade Mode takes: the game's 50, or what the player chose.
        int Most { get { int n; return int.TryParse(A.S.Get("GT5_PSP_CARS"), NumberStyles.None, CultureInfo.InvariantCulture, out n) && n > 0 ? n : 50; } }

        void Put(FrameworkElement e) { grid = null; place.Children.Clear(); place.Children.Add(e); S.Settle(); S.PutFirst(place); }
        void Read()
        {
            if (place.Children.Count == 0) Put(new Nothing("...", null));
            A.Saves.Ask("psp_cars.py", new[] { "list" }, delegate (Answer a)
            {
                if (closed) return;
                if (!a.Ok) { Put(new Nothing(a.Why == "look" ? "" : SaveWork.Line(a), null)); return; }
                cars = ModTools.Rows(a.R, "cars"); Start();
                if (cars.Count == 0) None();
                else if (!ModTools.True(a.R, "names")) Put(A.Cars.None(S, Read));
                else if (grid == null) Make(); else Fill(false);
            });
        }
        // Nothing brought over yet: how it goes.
        void None()
        {
            var p = new StackPanel { VerticalAlignment = VerticalAlignment.Center, HorizontalAlignment = HorizontalAlignment.Center, Width = 520 };
            p.Children.Add(CarLook.Row(A.P, new[] { A.Cars.Of("beat_91"), A.Cars.Of("f40_92"), A.Cars.Of("copen_activetop_02") }, 520, 190));
            for (int i = 1; i <= 3; i++)
            {
                var d = new DockPanel { Margin = new Thickness(0, i == 1 ? 24 : 12, 0, 0) }; var n = new Border { Width = 26, Height = 26, CornerRadius = new CornerRadius(13), Background = Ui.Card, Child = Ui.Bold(i.ToString(), 13, Ui.Text), Margin = new Thickness(0, 0, 14, 0) }; ((TextBlock)n.Child).HorizontalAlignment = HorizontalAlignment.Center;
                DockPanel.SetDock(n, Dock.Left); d.Children.Add(n); var t = Ui.Label(T.Get("g.psp." + i), 14.5, Ui.Text); t.TextWrapping = TextWrapping.Wrap; d.Children.Add(t); p.Children.Add(d);
            }
            Put(p);
        }
        // What is ticked as the page opens: nothing, or what Arcade Mode has.
        void Start() { picked.Clear(); if (arcade) foreach (var c in cars) if (ModTools.True(c, "arcade")) picked[ModTools.Str(c, "car")] = true; }
        static bool Free(Dictionary<string, object> c) { return !ModTools.True(c, "moved") && ModTools.True(c, "known"); }
        CarGrid.Item Made(Dictionary<string, object> c)
        {
            string id = ModTools.Str(c, "car"), name = ModTools.Str(c, "name"); if (name == "") name = ModTools.Str(c, "name_jp"); bool moved = ModTools.True(c, "moved");
            var car = A.Cars.By(Js.Int(c, "code", 0)); return new CarGrid.Item { C = car, Colour = Js.Int(c, "colour", -1), Name = car != null ? car.Full : name, Under = PageMods.Under(ModTools.Str(c, "colour_name").Trim(), Js.Int(c, "power", 0) > 0 ? Js.Int(c, "power", 0) + " PS" : ""), Tag = c,
                Corner = moved ? T.Get("psp.in") : "", Tick = arcade || Free(c) ? (bool?)picked.ContainsKey(id) : null };
        }
        readonly List<Dictionary<string, object>> shown = new List<Dictionary<string, object>>();      // what the search left
        void Fill(bool top)
        {
            var l = new List<CarGrid.Item>(); string[] w = BigList.Plain(looked).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            foreach (var c in cars) { var x = Made(c); string t = BigList.Plain(x.Name + " " + x.Under + (x.C == null ? "" : " " + x.C.Maker + " " + x.C.Drive)); bool ok = true; foreach (string s in w) ok &= t.IndexOf(s, StringComparison.Ordinal) >= 0; if (ok) l.Add(x); }
            shown.Clear(); foreach (var x in l) shown.Add((Dictionary<string, object>)x.Tag); grid.Set(l, top); Count();
        }
        void Count()
        {
            int free = 0, moved = 0, used = 0, change = 0; foreach (var c in cars) { if (Free(c)) free++; if (ModTools.True(c, "moved")) moved++; bool on = ModTools.True(c, "arcade"); if (on) used++; if (arcade && on != picked.ContainsKey(ModTools.Str(c, "car"))) change++; }
            if (arcade) { count.Text = string.Format(T.Get("cg.of"), picked.Count, Most); go.Words = T.Get("psp.use"); go.Active = change > 0; }
            else { count.Text = string.Format(T.Get("psp.count"), moved, cars.Count); go.Words = picked.Count == 0 ? T.Get("psp.bringall") : string.Format(T.Get("psp.bring"), picked.Count); go.Active = free > 0; }
        }
        void Make()
        {
            var d = new DockPanel(); var top = new DockPanel { Margin = new Thickness(4, 0, 12, 14) }; DockPanel.SetDock(top, Dock.Top); d.Children.Add(top);
            var which = new Segments(new[] { T.Get("psp.gt"), T.Get("psp.arcade") }, arcade ? 1 : 0) { Margin = new Thickness(0, 0, 14, 0) }; which.Changed += delegate (int i) { arcade = i == 1; Start(); Fill(true); }; var held = new Held(which); DockPanel.SetDock(held, Dock.Left); top.Children.Add(held);
            go = new Btn("", Look2.Main, Go) { Margin = new Thickness(12, 0, 0, 0) }; DockPanel.SetDock(go, Dock.Right); top.Children.Add(go);
            var every = new Btn(T.Get("sv.c.selall"), Look2.Plain, delegate
            {
                foreach (var c in shown) { string id = ModTools.Str(c, "car"); if (arcade ? picked.Count < Most : Free(c)) picked[id] = true; }
                grid.Remake(delegate (CarGrid.Item y) { return Made((Dictionary<string, object>)y.Tag); }); Count();
            }) { Margin = new Thickness(12, 0, 0, 0) }; DockPanel.SetDock(every, Dock.Right); top.Children.Add(every);
            count = Ui.Label("", 13.5, Ui.Dim); count.Margin = new Thickness(16, 0, 4, 0); DockPanel.SetDock(count, Dock.Right); top.Children.Add(count);
            find = new Field(looked, T.Get("search"), 60); find.Typed += delegate (string s) { looked = s; Fill(true); }; top.Children.Add(find);
            var g = new CarGrid(A.P); g.Pick += delegate (CarGrid.Item x)
            {
                if (x.Tick == null) { S.Say(T.Get("sv.f.again")); return; }
                string id = ModTools.Str((Dictionary<string, object>)x.Tag, "car"); if (!picked.Remove(id)) { if (arcade && picked.Count >= Most) { S.Say(string.Format(T.Get("rm.full"), Most)); return; } picked[id] = true; }
                g.Remake(delegate (CarGrid.Item y) { return Made((Dictionary<string, object>)y.Tag); }); Count();
            };
            d.Children.Add(g); Put(d); grid = g; Fill(true); S.Put(g, S.ByKeys);
        }
        void Go()
        {
            if (arcade) { Arcade(); return; }
            var l = new List<string>(picked.Keys); int n = l.Count == 0 ? cars.FindAll(Free).Count : l.Count;
            S.Ask(string.Format(T.Get("psp.sure"), n), T.Get("psp.how"), T.Get("psp.go"), T.Get("b.cancel"), delegate { Change(l.Count == 0 ? new[] { "move", "--all" } : new[] { "move", "--cars", string.Join(",", l.ToArray()) }, "psp.done", "count", null); }, null);
        }
        // First the ones that leave Arcade Mode, then the ones that come: there is room for them.
        void Arcade()
        {
            var on = new List<string>(); var off = new List<string>(); string most = Most.ToString(CultureInfo.InvariantCulture);
            foreach (var c in cars) { string id = ModTools.Str(c, "car"); bool was = ModTools.True(c, "arcade"), now = picked.ContainsKey(id); if (now && !was) on.Add(id); else if (was && !now) off.Add(id); }
            Action more = on.Count == 0 ? (Action)null : delegate { Change(new[] { "arcade", "--cars", string.Join(",", on.ToArray()), "--max", most }, "psp.arcade.done", "arcade", null); };
            if (off.Count > 0) Change(new[] { "arcade", "--cars", string.Join(",", off.ToArray()), "--off", "--max", most }, "psp.arcade.done", "arcade", more); else if (more != null) more();
        }
        void Change(string[] args, string say, string number, Action then)
        {
            A.Saves.Change("psp_cars.py", args, delegate (Answer a)
            {
                if (then != null) { then(); return; }
                int left = Js.Int(a.R, "left", 0);
                S.Say(string.Format(T.Get(say), Js.Int(a.R, number, 0)) + (left > 0 ? " " + string.Format(T.Get("psp.left"), left) : ""));
                if (!closed) Read();
            }, delegate { if (!closed) Read(); });
        }
    }
}
