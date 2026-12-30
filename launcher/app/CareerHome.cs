// The career once more: Shuffled career (the A-Spec and B-Spec events in other places, from a number) and New Game+ (the events start over,
// the garage stays, with the mods that make a second career another one). GT5\scripts\career_tool.py does both and says first what will be.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Threading;

namespace Gt5Launcher
{
    static class ShuffledCareer
    {
        const string Script = "career_tool.py";
        public static void Show(Shell s, Action<string> shot) { Open(s); Shots.Wait(300, delegate { return false; }); shot("shuffle"); s.CloseAll(); }
        static string Called(int place) { return T.Get("col.cat" + Math.Max(0, Math.Min(5, place / 100 - 1))) + " " + place % 100; }
        static string N(int v) { return v.ToString(CultureInfo.InvariantCulture); }

        public static void Open(Shell s)
        {
            var A = s.A; Layer l = null; int on = -1, seed = A.Look ? 48151 : new Random().Next(1, 99999); var p = new StackPanel { Margin = new Thickness(4, 0, 12, 12) };
            var number = new Field(N(seed), "", 9) { Width = 150 }; number.Box.FontSize = 18; var prizes = new OnOff(false, T.Get("on"), T.Get("off")); var state = new StackPanel { Orientation = Orientation.Horizontal, Height = 34, Margin = new Thickness(0, 0, 0, 14) }; var list = new StackPanel(); Action look = null;
            Func<int> typed = delegate { int n; return int.TryParse(number.Box.Text.Trim(), NumberStyles.None, CultureInfo.InvariantCulture, out n) ? n : -1; };
            // The number, another one, and off with it.
            var top = new DockPanel { Margin = new Thickness(0, 0, 0, 14) }; p.Children.Add(state); p.Children.Add(top);
            var go = new Btn(T.Get("sh.start"), Look2.Main, delegate
            {
                int n = typed(); if (n < 0) { number.Box.Focus(); number.Box.SelectAll(); return; } var a = new List<string> { "shuffle", "--seed", N(n) }; if (prizes.S.Value) a.Add("--prize-cars");
                A.Saves.Change(Script, a, delegate { A.Mods.Touch(); A.Say(T.Get("sh.done")); s.Close(l); }, null);
            }); DockPanel.SetDock(go, Dock.Right); top.Children.Add(go);
            var left = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Left }; left.Children.Add(number); left.Children.Add(new Btn(T.Get("sh.again"), Look2.Plain, delegate { number.Box.Text = N(new Random().Next(1, 99999)); }) { Margin = new Thickness(10, 0, 0, 0) }); top.Children.Add(left);
            var rows = new RowList { Margin = new Thickness(10, 0, 0, 0) }; rows.Add(T.Get("sh.prizes"), T.Get("sh.prizes.u"), prizes); p.Children.Add(rows); p.Children.Add(list);
            var wait = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(350) }; wait.Tick += delegate { wait.Stop(); look(); }; number.Typed += delegate { wait.Stop(); wait.Start(); };
            int asked = 0;
            look = delegate
            {
                int n = typed(), mine = ++asked; if (n < 0) return;
                A.Saves.Ask(Script, new[] { "shuffle", "--seed", N(n), "--look" }, delegate (Answer a)
                {
                    if (mine != asked) return; list.Children.Clear(); if (!a.Ok) { s.Settle(); return; } on = Js.Int(a.R, "on", -1); state.Children.Clear(); state.Visibility = on >= 0 ? Visibility.Visible : Visibility.Collapsed;
                    if (on >= 0)
                    {
                        var h = Ui.Bold(string.Format(T.Get("sh.on"), on), 15, Ui.Text); h.VerticalAlignment = VerticalAlignment.Center; h.Margin = new Thickness(0, 0, 16, 0); state.Children.Add(h);
                        state.Children.Add(new Btn(T.Get("sh.orig"), Look2.Plain, delegate { if (!A.Look && !A.Free()) return; A.Saves.Ask(Script, new[] { "shuffle", "--off" }, delegate (Answer b) { if (!b.Ok) { if (b.Why != "look") A.Say(SaveWork.Line(b)); return; } A.Mods.Touch(); look(); }); }));
                    }
                    int cat = -1; WrapPanel w = null;
                    foreach (var e in ModTools.Rows(a.R, "places"))
                    {
                        int place = Js.Int(e, "place", 0), from = Js.Int(e, "from", 0), c = place / 100; if (c != cat) { cat = c; var hc = CarCard.Head("A-Spec, " + T.Get("col.cat" + Math.Max(0, Math.Min(5, c - 1)))); hc.Margin = new Thickness(0, 22, 0, 12); list.Children.Add(hc); w = new WrapPanel { Margin = new Thickness(0, 0, -14, 0) }; list.Children.Add(w); }
                        const double W = 232, H = 100; var q = new StackPanel { Width = W, Margin = new Thickness(0, 0, 14, 16) }; var tr = Js.Strings(e, "tracks"); var g = new Grid { Height = H }; q.Children.Add(g); g.Children.Add(RaceLook.Scene(A.P, tr.Count == 0 ? "" : tr[0].StartsWith("r_") ? tr[0].Substring(2) : tr[0], null, W, H)); CarCard.Corner(g, from == place ? "" : string.Format(T.Get("sh.was"), Called(from)));
                        string known = GamePics.Event(A.P, Js.Int(e, "file", 0)); if (known == "") known = Called(place); var line = Ui.Bold(known, 14, Ui.Text); line.ToolTip = known; line.Margin = new Thickness(2, 7, 2, 0); q.Children.Add(line);
                        var u = Ui.Label(string.Join(", ", Js.Strings(e, "names").ToArray()), 12.5, Ui.Dim); u.ToolTip = u.Text; u.Margin = new Thickness(2, 2, 2, 0); q.Children.Add(u); w.Children.Add(q);
                    }
                    s.Settle(); if (s.Current == null || PresentationSource.FromVisual(s.Current) == null) s.PutFirst(top);
                });
            };
            state.Visibility = Visibility.Collapsed; l = s.Sheet2(T.Get("mk.shuffle"), new Scroll(p), 1048, 640, delegate { wait.Stop(); asked++; }); look();
        }
    }

    static class NewCareer
    {
        const string Script = "career_tool.py";
        public static void Show(Shell s, Action<string> shot) { Open(s); Shots.Wait(300, delegate { return false; }); shot("newgame"); s.CloseAll(); }
        static FrameworkElement Side(string head, WrapPanel w) { var p = new StackPanel(); p.Children.Add(CarCard.Head(head)); w.Margin = new Thickness(0, 14, 0, 0); p.Children.Add(w); return new Border { CornerRadius = new CornerRadius(8), Background = Ui.Card, Padding = new Thickness(22, 18, 10, 18), MinHeight = 118, Child = p }; }

        public static void Open(Shell s)
        {
            var A = s.A; Layer l = null; var p = new StackPanel { Margin = new Thickness(4, 0, 12, 12) };
            var head = new DockPanel { Margin = new Thickness(0, 0, 0, 18) }; p.Children.Add(head); var t = Ui.Bold(T.Get("ng.t"), 20, Ui.Text); t.TextWrapping = TextWrapping.Wrap; var u = Ui.Label(T.Get("ng.safe"), 13.5, Ui.Dim); u.TextWrapping = TextWrapping.Wrap; u.Margin = new Thickness(0, 5, 0, 0);
            var two = new Grid(); two.ColumnDefinitions.Add(new ColumnDefinition()); two.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(14) }); two.ColumnDefinitions.Add(new ColumnDefinition()); p.Children.Add(two);
            var lic = new Switch(false); var lev = new Switch(false); string[] money = { T.Get("ng.keep"), T.Get("ng.zero") }; var cash = new Segments(money, 0); bool poor = false; Dictionary<string, object> r = null; Action counts = null;
            counts = delegate
            {
                two.Children.Clear(); if (r == null) return; var a = new WrapPanel(); var b = new WrapPanel(); Action<bool, int, string, string> put = delegate (bool again, int n, string unit, string name) { (again ? a : b).Children.Add(CarLook.Figure(CarLook.Num(n), unit, T.Get(name))); };
                put(true, Js.Int(r, "races", 0), "", "ng.races"); put(true, Js.Int(r, "special", 0), "", "ng.special"); put(true, Js.Int(r, "prizes", 0), "", "sh.prizes"); put(false, Js.Int(r, "cars", 0), "", "ng.cars"); put(poor, Js.Int(r, "credits", 0), "Cr.", "ng.money"); put(lev.Value, Js.Int(r, "aspec", 0), "", "ng.level"); put(lic.Value, Js.Int(r, "licences", 0), "", "ng.lic");
                two.Children.Add(Side(T.Get("ng.again"), a)); var c = Side(T.Get("ng.stays"), b); Grid.SetColumn(c, 2); two.Children.Add(c); s.Settle();
            };
            lic.Changed += delegate { counts(); }; lev.Changed += delegate { counts(); }; cash.Changed += delegate (int i) { poor = i == 1; counts(); };
            var q = new RowList { Margin = new Thickness(10, 14, 0, 0) }; q.Add(T.Get("sv.plus.lic"), null, lic); q.Add(T.Get("sv.plus.lev"), null, lev); q.Add(T.Get("ng.money"), null, cash); p.Children.Add(q);
            // The mods that make it another career.
            var h = CarCard.Head(T.Get("ng.twist")); h.Margin = new Thickness(0, 24, 0, 6); p.Children.Add(h); var m = new RowList { Margin = new Thickness(10, 0, 0, 0) }; p.Children.Add(m); var mix = new Switch(false); m.Add(T.Get("g.shuffle"), T.Get("g.shuffle.l"), mix);
            var hr = Gallery.Row("GT5_HARD_MODE"); int hard = 0; for (int i = 0; hr != null && i < hr.Choices.Length; i++) if (Array.IndexOf(hr.Choices[i].Value.Split('|'), A.S.Get("GT5_HARD_MODE")) >= 0) hard = i; int hard0 = hard;
            if (hr != null) { var n = new List<string>(); foreach (var c in hr.Choices) n.Add(T.Of(c.Name)); var v = new Segments(n.ToArray(), hard); v.Changed += delegate (int i) { hard = i; }; m.Add(T.Get("g.hardmode"), T.Get("g.hardmode.l"), v); }
            bool hc0 = A.S.Get("GT5_HARDCORE") == "1"; var core = new Switch(hc0); m.Add(T.Get("g.hardcore"), T.Get("g.hardcore.l"), core);
            var go = new Btn(T.Get("ng.go"), Look2.Main, delegate
            {
                var a = new List<string> { "new-game-plus" }; if (lic.Value) a.Add("--licences"); if (lev.Value) a.Add("--levels"); if (poor) { a.Add("--credits"); a.Add("0"); }
                A.Saves.Change(Script, a, delegate
                {
                    if (hard != hard0) A.S.Set("GT5_HARD_MODE", hr.Choices[hard].Value.Split('|')[0]); if (core.Value != hc0) A.S.Set("GT5_HARDCORE", core.Value ? "1" : ""); if (hard != hard0 || core.Value != hc0) A.Save();
                    if (mix.Value) A.Saves.Ask(Script, new[] { "shuffle", "--seed", new Random().Next(1, 99999).ToString(CultureInfo.InvariantCulture) }, delegate (Answer b) { A.Mods.Touch(); if (!b.Ok && b.Why != "look") A.Say(SaveWork.Line(b)); });
                    s.Close(l); A.Say(T.Get("ng.done"));
                }, null);
            }) { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(20, 0, 0, 0) }; DockPanel.SetDock(go, Dock.Right); head.Children.Add(go); var words = new StackPanel(); words.Children.Add(t); words.Children.Add(u); head.Children.Add(words);
            l = s.Sheet2(T.Get("sv.plus"), new Scroll(p), 960, 640, null);
            A.Saves.Ask(Script, new[] { "new-game-plus", "--look" }, delegate (Answer a)
            {
                if (a.Ok) { r = a.R; counts(); return; } if (a.Why == "look") return; p.Children.Clear(); p.Children.Add(new Nothing(SaveWork.Line(a), null)); s.Settle();
            });
        }
    }
}
