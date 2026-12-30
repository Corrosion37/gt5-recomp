// Traffic: one lap of the Nürburgring in the player's own car, through slow cars spread over the first kilometres. GT5\scripts\career_race.py
// makes the race and reads the times.
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;

namespace Gt5Launcher
{
    static class Traffic
    {
        static readonly string[] Amount = { "light", "medium", "heavy" }, Times = { "day", "evening", "night" };
        static readonly int[] Many = { 7, 11, 15 };
        public static void Show(Shell s, Action<string> shot) { Open(s); Shots.Wait(300, delegate { return false; }); shot("traffic"); s.CloseAll(); }

        // The picture of the lap: the track, the light of the hour, and as many cars as there will be.
        static FrameworkElement Scene(Shell s, int many, string time)
        {
            var A = s.A; const double W = 980, H = 250; var g = new Grid { Width = W, Height = H, HorizontalAlignment = HorizontalAlignment.Left }; string track = time == "day" ? "nurburgring" : "nurburgring_daynight"; var photo = GamePics.Photo(A.P, track) ?? GamePics.Photo(A.P, "nurburgring");
            var b = new Border { CornerRadius = new CornerRadius(8), Background = CarLook.Floor }; if (photo != null) b.Background = new ImageBrush(photo) { Stretch = Stretch.UniformToFill, AlignmentY = AlignmentY.Center }; g.Children.Add(b);
            Color tint = time == "night" ? Color.FromArgb(190, 6, 10, 24) : time == "evening" ? Color.FromArgb(110, 70, 30, 14) : Color.FromArgb(40, 10, 12, 16); g.Children.Add(new Border { CornerRadius = new CornerRadius(8), Background = new SolidColorBrush(tint) });
            g.Children.Add(new Border { CornerRadius = new CornerRadius(8), Background = new LinearGradientBrush(Color.FromArgb(200, 12, 14, 18), Color.FromArgb(20, 12, 14, 18), 0) });
            string[] slow = { "_500_f_68", "beat_91", "copen_activetop_02", "fit_w_01", "vitz_f_99", "march_12c_5d_03", "life_step_van_72", "_1100_standard_type11_49", "wagon_r_rr_98", "today_g_85", "mini_cooper_13i_98", "s500_63", "_360_young_ss_70", "prius_g_02", "capuccino_91" };
            var cars = new List<Car>(); foreach (string k in slow) { var c = A.Cars.Of(k); if (c != null && GamePics.Car(A.P, k) != null) cars.Add(c); } var row = new Canvas { ClipToBounds = true }; g.Children.Add(row);
            if (cars.Count > 0) for (int i = many - 1; i >= 0; i--)        // the far ones first: small, high and to the right
            {
                double far = many == 1 ? 0 : i / (double)(many - 1), w = 230 - 170 * Math.Sqrt(far); var p = new Image { Source = GamePics.Car(A.P, cars[i % cars.Count].Label), Width = w, Stretch = Stretch.Uniform }; RenderOptions.SetBitmapScalingMode(p, BitmapScalingMode.HighQuality); p.Opacity = 1 - 0.35 * far;
                Canvas.SetLeft(p, 330 + 590 * Math.Pow(far, 0.8)); Canvas.SetTop(p, H - 24 - w * 0.5 - 118 * far - (i % 2) * 10); row.Children.Add(p);
            }
            var t = new StackPanel { Margin = new Thickness(26, 26, 0, 0), HorizontalAlignment = HorizontalAlignment.Left, Width = 330 }; t.Children.Add(Ui.Label("N\u00fcrburgring Nordschleife", 13.5, Ui.Dim)); var n = Ui.Bold(string.Format(T.Get("cr.slow"), many), 25, Ui.Text); n.TextWrapping = TextWrapping.Wrap; n.Margin = new Thickness(0, 6, 0, 6); t.Children.Add(n);
            var u = Ui.Label(T.Get("cr.slow.u"), 14, Ui.Text); u.TextWrapping = TextWrapping.Wrap; t.Children.Add(u); g.Children.Add(t); return g;
        }
        public static void Open(Shell s)
        {
            var A = s.A; Layer l = null; A.Cars.Want(); if (A.Cars.List().Count == 0) { l = s.Sheet2(T.Get("cr.traffic"), A.Cars.None(s, delegate { s.Close(l); Open(s); }), 1048, 640, null); return; }
            var p = new StackPanel { Margin = new Thickness(4, 0, 12, 12) }; Action<Answer> show = null; Dictionary<string, object> last = null;
            show = delegate (Answer a)
            {
                if (a != null) last = a.R; if (last == null) return; int mark = Kept.Of(s, p); p.Children.Clear(); bool on = ModTools.True(last, "on"); string cars = ModTools.Str(last, "cars"), time = ModTools.Str(last, "time"); int at = Math.Max(0, Array.IndexOf(Amount, cars));
                var g = (Grid)Scene(s, Many[at], time); p.Children.Add(g); var foot = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Bottom, HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(26, 0, 0, 22) }; g.Children.Add(foot);
                if (!on) foot.Children.Add(new Btn(T.Get("sea.put"), Look2.Main, delegate { CareerRaces.Ask(A, show, "traffic", "on"); })); else if (A.Game.State == GameState.Idle) foot.Children.Add(new Btn(T.Get("play"), Look2.Main, delegate { s.CloseAll(); A.ShowPlay(); A.Game.Play(); }));
                var q = new RowList { Margin = new Thickness(13, 10, 13, 0) }; p.Children.Add(q);
                Choice(A, q, "cr.cars", Amount, new[] { Many[0].ToString(), Many[1].ToString(), Many[2].ToString() }, "--cars", cars, show); Choice(A, q, "rm.time", Times, new[] { T.Get("cr.day"), T.Get("cr.evening"), T.Get("cr.night") }, "--time", time, show);
                if (on) CareerRaces.Switch(A, q, "traffic", true, show);
                var h = CarCard.Head(T.Get("cr.times")); h.Margin = new Thickness(0, 20, 0, 12); p.Children.Add(h); var w = new WrapPanel(); p.Children.Add(w); var best = Js.Sub(last, "best");
                for (int i = 0; i < Amount.Length; i++)
                {
                    var b = best == null ? null : Js.Sub(best, Amount[i]); int by = b == null ? 0 : Math.Max(0, Js.Int(b, "cars", 0) - Js.Int(b, "pos", 0)); var c = new StackPanel(); c.Children.Add(Ui.Label(string.Format(T.Get("cr.ncars"), Many[i]), 13, Ui.Dim));
                    c.Children.Add(Ui.Bold(b == null ? "\u2013" : RaceLook.Time(Js.Int(b, "ms", 0)), 24, b == null ? Ui.Dim : Ui.Text)); c.Children.Add(Ui.Label(b == null ? T.Get("cr.notyet") : by >= Many[i] ? T.Get("cr.passall") : string.Format(T.Get("cr.passed"), by, Many[i]), 13, Ui.Dim));
                    w.Children.Add(new Border { Width = 308, CornerRadius = new CornerRadius(8), Background = Ui.Card, Padding = new Thickness(18, 14, 18, 16), Margin = new Thickness(0, 0, 12, 0), Child = c });
                }
                s.Settle(); Kept.Back(s, p, mark);
            };
            l = s.Sheet2(T.Get("cr.traffic"), new Scroll(p), 1048, 640, null); CareerRaces.Ask(A, show, "traffic", "show");
        }
        static void Choice(Hub A, RowList p, string name, string[] ids, string[] names, string arg, string now, Action<Answer> show)
        {
            var v = new Segments(names, Array.IndexOf(ids, now)); v.Changed += delegate (int i) { CareerRaces.Ask(A, show, "traffic", "set", arg, ids[i]); }; p.Add(T.Get(name), null, v);
        }
    }
}
