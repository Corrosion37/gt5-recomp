// Rivals: twelve drivers to beat one after the other, each car for the taking once its driver is beaten. GT5\scripts\career_race.py makes
// the races and reads who won; the race that is next stands in GT Mode's first A-Spec event, and the game takes it from there by itself.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    // What the windows of the career's races have in common.
    static class CareerRaces
    {
        const string Script = "career_race.py";
        // on, off, new, set and show touch nothing of the save: they go while the game runs too.
        // One after the other: of two quick presses the second counts.
        static readonly Queue<Action> line = new Queue<Action>(); static bool asking;
        static void Next() { if (!asking && line.Count > 0) { asking = true; line.Dequeue()(); } }
        public static void Ask(Hub A, Action<Answer> ok, params string[] args)
        {
            line.Enqueue(delegate { One(A, ok, args); }); Next();
        }
        static void One(Hub A, Action<Answer> ok, string[] args)
        {
            A.Saves.Ask(Script, args, delegate (Answer a)
            {
                asking = false; Next();
                if (a.Ok) { ok(a); return; }
                if (a.Why != "look") A.Say(a.Why == "notgame" ? T.Get("cr.notgame") : SaveWork.Line(a));
                ok(null);
            });
        }
        public static void Change(Hub A, Action<Answer> ok, params string[] args) { A.Saves.Change(Script, args, ok, null); }
        // The switch, with the place in the game under it.
        public static void Switch(Hub A, RowList p, string kind, bool on, Action<Answer> then)
        {
            var v = new OnOff(on, T.Get("on"), T.Get("off"));
            v.S.Changed += delegate (bool now) { Ask(A, then, kind, now ? "on" : "off", "--lang", T.Lang); };
            p.Add(T.Get("sea.ingame"), T.Get("cr.where"), v);
        }
        public static string Laps(Dictionary<string, object> r)
        {
            int n = Js.Int(r, "laps", 0); return string.Format(T.Get(n == 1 ? "cr.lap" : "cr.laps"), n);
        }
    }

    // What the windows of the career's races draw: a track's map with its name, a bar for how good somebody is at something, a race time.
    static class RaceLook
    {
        // The map on its own card; without the picture the card holds the name alone.
        public static Border Map(Paths p, string track, double w, double h)
        {
            var b = new Border { Width = w, Height = h, CornerRadius = new CornerRadius(8), Background = Ui.Card, ClipToBounds = true }; var pic = GamePics.Map(p, track);
            if (pic != null) { var i = new Image { Source = pic, Stretch = Stretch.Uniform, Margin = new Thickness(w * 0.05, h * 0.05, w * 0.05, h * 0.05) }; RenderOptions.SetBitmapScalingMode(i, BitmapScalingMode.HighQuality); b.Child = i; }
            return b;
        }
        // A car's photo has a haze around the car out to its corners: it fades away before them.
        public static readonly Brush Edge = Fade();
        static Brush Fade() { var g = new RadialGradientBrush { RadiusX = 0.52, RadiusY = 0.56 }; g.GradientStops.Add(new GradientStop(Colors.Black, 0.74)); g.GradientStops.Add(new GradientStop(Color.FromArgb(0, 0, 0, 0), 1)); g.Freeze(); return g; }
        // A track: its photo with the map in a corner, or the map alone; with a car: the car on it. What is there is drawn.
        public static Border Scene(Paths p, string track, Car car, double w, double h)
        {
            var b = new Border { Width = w, Height = h, CornerRadius = new CornerRadius(8), Background = CarLook.Floor, ClipToBounds = true }; var g = new Grid { ClipToBounds = true }; b.Child = g;
            var photo = GamePics.Photo(p, track); var map = GamePics.Map(p, track); var c = car == null ? null : GamePics.Car(p, car.Label);
            if (photo != null) b.Background = new ImageBrush(photo) { Stretch = Stretch.UniformToFill };
            if (photo != null) g.Children.Add(new Border { CornerRadius = new CornerRadius(8), Background = new LinearGradientBrush(Color.FromArgb(c != null ? (byte)120 : (byte)70, 10, 12, 16), Color.FromArgb(c != null ? (byte)160 : (byte)110, 10, 12, 16), 90) });
            if (c != null) { var i = new Image { Source = c, OpacityMask = Edge, Stretch = Stretch.Uniform, Width = w * 0.80, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(-w * 0.04, 0, 0, -h * 0.03) }; RenderOptions.SetBitmapScalingMode(i, BitmapScalingMode.HighQuality); g.Children.Add(i); }
            if (map != null)
            {
                bool all = photo == null && c == null; var i = new Image { Source = map, Stretch = Stretch.Uniform, Width = all ? Math.Min(w * 0.86, h * 1.6) : Math.Min(w * 0.38, h * 0.95), HorizontalAlignment = all ? HorizontalAlignment.Center : HorizontalAlignment.Right, VerticalAlignment = all ? VerticalAlignment.Center : c != null ? VerticalAlignment.Top : VerticalAlignment.Bottom, Margin = new Thickness(0, all ? 0 : 4, all ? 0 : 4, all ? 0 : 4) };
                RenderOptions.SetBitmapScalingMode(i, BitmapScalingMode.HighQuality); g.Children.Add(i);
            }
            return b;
        }
        public static FrameworkElement Bar(string name, int of100, double w)
        {
            var g = new Grid { Width = w, Margin = new Thickness(0, 0, 26, 0) }; var p = new StackPanel(); p.Children.Add(Ui.Label(name, 12.5, Ui.Dim));
            var rail = new Grid { Height = 5, Margin = new Thickness(0, 6, 0, 0) }; rail.Children.Add(new Border { CornerRadius = new CornerRadius(2.5), Background = Ui.Hot });
            rail.Children.Add(new Border { CornerRadius = new CornerRadius(2.5), Background = Ui.Text, HorizontalAlignment = HorizontalAlignment.Left, Width = w * Math.Max(0.06, Math.Min(1, (of100 - 50) / 50.0)) }); p.Children.Add(rail); g.Children.Add(p); return g;
        }
        public static string Time(long ms) { return (ms / 60000).ToString(CultureInfo.InvariantCulture) + ":" + (ms % 60000 / 1000.0).ToString("00.000", CultureInfo.InvariantCulture); }
        // The place in the game with the switch, and the way there while the game isn't running.
        public static void InGame(Shell s, StackPanel into, string kind, bool on, Action<Answer> then)
        {
            var l = new RowList { Margin = new Thickness(13, 14, 13, 0) }; CareerRaces.Switch(s.A, l, kind, on, then); into.Children.Add(l);
        }
    }

    // A driver by the helmet: two colours, a pattern and the number.
    class Helmet : FrameworkElement
    {
        static readonly int[][] Paint = {      // shell, second colour, the card behind; in the order of the rivals
            new[] { 0xF2E6CC, 0x2F7F79, 0x24504D, 0 }, new[] { 0xF0B429, 0x20242C, 0x5A4413, 1 }, new[] { 0xF5F5F2, 0xC8202B, 0x4A1F24, 2 }, new[] { 0x1F5A3C, 0xF2E6CC, 0x17382A, 0 },
            new[] { 0xE98BA5, 0xFFFFFF, 0x55303C, 3 }, new[] { 0x2B4C8C, 0xF2E6CC, 0x1C2D50, 1 }, new[] { 0x3E9BD1, 0xF0B429, 0x1C435A, 2 }, new[] { 0x20242C, 0xE2622B, 0x4B2716, 3 },
            new[] { 0xFFFFFF, 0x6A4BA3, 0x33274C, 0 }, new[] { 0xB9BEC6, 0x20242C, 0x33383F, 1 }, new[] { 0xC8202B, 0xF0B429, 0x4A171C, 2 }, new[] { 0x14161B, 0xD9B45B, 0x2B2618, 0 } };
        static readonly Geometry Shell1 = Geometry.Parse("M10,60 C4,30 24,7 54,7 C80,7 95,24 96,47 L96,50 L66,50 C59,50 56,56 58,62 L64,80 C65,86 61,90 55,90 L28,90 C18,90 12,76 10,60 Z"),
            Jaw = Geometry.Parse("M61,71 L95,71 L90,84 C88,89 84,91 78,91 L57,91 C63,90 65,86 64,80 Z"), Glass = Geometry.Parse("M96,50 L66,50 C59,50 56,56 58,62 L61,71 L95,71 C97,64 97,57 96,50 Z"),
            Shine = Geometry.Parse("M67,54 L93,54 L92.5,57 L64,57 C64,55.5 65,54 67,54 Z");
        readonly int n; readonly string number; readonly bool pale;
        static Brush B(int c) { var b = new SolidColorBrush(Ui.Rgb(c)); b.Freeze(); return b; }
        public static Brush Back(int n) { return B(Paint[(n - 1) % Paint.Length][2]); }
        public Helmet(int n, double size, bool pale) { this.n = (n - 1) % Paint.Length; number = n.ToString(CultureInfo.InvariantCulture); this.pale = pale; Width = Height = size; IsHitTestVisible = false; if (pale) Opacity = 0.5; }
        protected override void OnRender(DrawingContext g)
        {
            int[] p = Paint[n]; Brush a = B(p[0]), b = B(p[1]); g.PushTransform(new ScaleTransform(Width / 100, Height / 100));
            g.DrawGeometry(a, null, Shell1); g.PushClip(Shell1);
            if (p[3] == 0) g.DrawGeometry(b, null, Geometry.Parse("M0,42 C20,28 60,24 100,36 L100,46 C60,35 24,38 0,54 Z"));
            else if (p[3] == 1) { g.DrawGeometry(b, null, Geometry.Parse("M38,0 L52,0 L30,100 L16,100 Z")); g.DrawGeometry(b, null, Geometry.Parse("M57,0 L62,0 L40,100 L35,100 Z")); }
            else if (p[3] == 2) g.DrawGeometry(b, null, Geometry.Parse("M0,0 L100,0 L100,30 C70,22 40,30 0,64 Z"));
            else for (int y = 0; y < 3; y++) for (int x = 0; x < 13; x++) if ((x + y) % 2 == 0) g.DrawRectangle(b, null, new Rect(x * 8, 22 + y * 7, 8, 7));
            g.DrawGeometry(new LinearGradientBrush(Color.FromArgb(0, 0, 0, 0), Color.FromArgb(90, 0, 0, 0), 70), null, Shell1); g.Pop();
            g.DrawGeometry(a, null, Jaw); g.DrawGeometry(new SolidColorBrush(Color.FromArgb(70, 0, 0, 0)), null, Jaw); g.DrawGeometry(B(0x15181E), null, Glass); g.DrawGeometry(new SolidColorBrush(Color.FromArgb(120, 255, 255, 255)), null, Shine);
            g.DrawEllipse(Brushes.White, null, new Point(33, 62), 15, 15);
            var t = new FormattedText(number, CultureInfo.InvariantCulture, FlowDirection.LeftToRight, new Typeface(new FontFamily("Segoe UI"), FontStyles.Normal, FontWeights.Bold, FontStretches.Normal), number.Length > 1 ? 17 : 21, B(0x14161B), 1.0);
            g.DrawText(t, new Point(33 - t.Width / 2, 62 - t.Height / 2)); g.Pop();
        }
    }

    static class Rivals
    {
        // One of the twelve at the bottom.
        class Face : Stop
        {
            readonly Border ring; bool chosen; public bool Chosen { set { chosen = value; Look(); } }
            public Face(int n, string name, string state, bool there, bool now, double w, Action a)
            {
                Say = name + ", " + state; Cursor = Cursors.Hand; Width = w; BorderThickness = new Thickness(0); Padding = new Thickness(0); Margin = new Thickness(0, 0, 10, 14); Click += a;
                var g = new Grid { Height = 86 }; g.Children.Add(new Border { CornerRadius = new CornerRadius(8), Background = there ? Helmet.Back(n) : Ui.Card }); var h = new Helmet(n, 66, !there) { VerticalAlignment = VerticalAlignment.Center }; g.Children.Add(h);
                ring = new Border { CornerRadius = new CornerRadius(8), BorderThickness = new Thickness(2) }; g.Children.Add(ring);
                var p = new StackPanel(); p.Children.Add(g); var t = Ui.Label(name, 13, there ? Ui.Text : Ui.Dim); t.Margin = new Thickness(2, 6, 0, 0); p.Children.Add(t); var u = Ui.Label(state, 12, now ? Ui.Text : Ui.Dim); u.Margin = new Thickness(2, 1, 0, 0); p.Children.Add(u); Child = p; Look();
            }
            protected override void Look() { if (ring != null) ring.BorderBrush = mark ? Ui.Text : chosen ? Ui.Red : over ? Ui.Dim : Ui.None; }
        }
        public static void Show(Shell s, Action<string> shot) { Open(s); Shots.Wait(300, delegate { return false; }); shot("rivals"); s.CloseAll(); }

        public static void Open(Shell s)
        {
            var A = s.A; Layer l = null; A.Cars.Want();
            if (A.Cars.List().Count == 0) { l = s.Sheet2(T.Get("cr.rivals"), A.Cars.None(s, delegate { s.Close(l); Open(s); }), 1048, 640, null); return; }
            var p = new StackPanel { Margin = new Thickness(4, 0, 12, 12) }; var scroll = new Scroll(p); Dictionary<string, object> last = null; int seen = 0; Action fill = null; string lang = T.Lang;
            Action<Answer> show = delegate (Answer a) { if (a != null) { last = a.R; seen = 0; } if (last != null) fill(); };
            fill = delegate
            {
                bool there = ModTools.True(last, "there"), keep = s.Current is Face; int next = Js.Int(last, "next", 1), claim = 0; var rows = new List<Dictionary<string, object>>(ModTools.Rows(last, "rivals"));
                foreach (var r in rows) if (claim == 0 && ModTools.True(r, "won") && !ModTools.True(r, "given")) claim = Js.Int(r, "n", 0);
                if (seen == 0) seen = claim > 0 ? claim : next > 0 ? next : rows.Count; int mark = Kept.Of(s, p); p.Children.Clear();
                foreach (var r in rows) if (Js.Int(r, "n", 0) == seen) p.Children.Add(Hero(s, r, there, next, rows.Count, show, lang));
                if (there) RaceLook.InGame(s, p, "rivals", ModTools.True(last, "on"), show);
                var w = new WrapPanel { Margin = new Thickness(0, 20, -12, 0) }; Face put = null;
                foreach (var r in rows)
                {
                    int n = Js.Int(r, "n", 0); bool won = ModTools.True(r, "won"), given = ModTools.True(r, "given"), now = there && n == next;
                    string state = given ? T.Get("cr.yours") : won ? T.Get("cr.beaten") : now ? T.Get("cr.next") : Js.Int(r, "limit", 0) > 0 ? CarLook.Num(Js.Int(r, "limit", 0)) + " PS" : ModTools.Str(r, "track");
                    var f = new Face(n, ModTools.Str(r, "name"), state, !there || won || now, now || won && !given, 152, delegate { seen = n; fill(); }) { Chosen = n == seen }; if (n == seen) put = f; w.Children.Add(f);
                }
                p.Children.Add(w);
                if (there) p.Children.Add(new Btn(T.Get("cr.again"), Look2.Plain, delegate { s.Ask(T.Get("cr.again"), T.Get("cr.again.t"), T.Get("cr.new"), T.Get("b.cancel"), delegate { CareerRaces.Ask(A, show, "rivals", "new", "--lang", lang); }, null); }) { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(0, 4, 0, 0) });
                s.Settle(); if (keep && put != null) s.Put(put, s.ByKeys); else Kept.Back(s, p, mark);
            };
            l = s.Sheet2(T.Get("cr.rivals"), scroll, 1048, 640, null);
            CareerRaces.Ask(A, show, "rivals", "show", "--lang", lang);
        }
        // The one who is looked at: the car, who it is, the race, and what to do now.
        static FrameworkElement Hero(Shell s, Dictionary<string, object> r, bool there, int next, int all, Action<Answer> show, string lang)
        {
            var A = s.A; int n = Js.Int(r, "n", 0), limit = Js.Int(r, "limit", 0), ms = Js.Int(r, "ms", 0), tries = Js.Int(r, "tries", 0); bool won = ModTools.True(r, "won"), given = ModTools.True(r, "given"); var car = A.Cars.Of(ModTools.Str(r, "car"));
            var d = new DockPanel { Height = 236 }; var left = new Grid { Width = 392, Height = 236, Margin = new Thickness(0, 0, 28, 0) }; DockPanel.SetDock(left, Dock.Left); d.Children.Add(left);
            if (car != null)
            {
                left.Children.Add(CarLook.Photo(A.P, car, 392, 236)); var c = Ui.Bold(ModTools.Str(r, "car_name"), 13.5, Ui.Text); c.ToolTip = c.Text; c.VerticalAlignment = VerticalAlignment.Bottom; c.Margin = new Thickness(14, 0, 14, 28); left.Children.Add(c);
                var u = Ui.Label(CarLook.Line(car), 12.5, Ui.Dim); u.VerticalAlignment = VerticalAlignment.Bottom; u.Margin = new Thickness(14, 0, 14, 10); left.Children.Add(u);
            }
            else { left.Children.Add(new Border { CornerRadius = new CornerRadius(8), Background = Helmet.Back(n) }); left.Children.Add(new Helmet(n, 170, false)); }
            var g = new Grid(); d.Children.Add(g); var t = new StackPanel(); g.Children.Add(t);
            var head = new StackPanel { Orientation = Orientation.Horizontal }; if (car != null) { var h = new Grid { Width = 64, Height = 64, Margin = new Thickness(0, 0, 16, 0) }; h.Children.Add(new Border { CornerRadius = new CornerRadius(8), Background = Helmet.Back(n) }); h.Children.Add(new Helmet(n, 52, false)); head.Children.Add(h); }
            var who = new StackPanel { VerticalAlignment = VerticalAlignment.Center }; who.Children.Add(Ui.Label(string.Format(T.Get("cr.of"), n, all), 12.5, Ui.Dim)); who.Children.Add(Ui.Bold(ModTools.Str(r, "name"), 24, Ui.Text)); head.Children.Add(who); t.Children.Add(head);
            var q = Ui.Label("\u201C" + ModTools.Str(r, "says") + "\u201D", 15.5, Ui.Text); q.Margin = new Thickness(0, 14, 0, 16); t.Children.Add(q);
            var w = new WrapPanel(); w.Children.Add(CarLook.Figure(ModTools.Str(r, "track"), "", CareerRaces.Laps(r))); if (limit > 0) w.Children.Add(CarLook.Figure(CarLook.Num(limit), "PS", T.Get("cr.most"))); w.Children.Add(CarLook.Figure(CarLook.Num(Js.Int(r, "prize", 0)), "Cr.", T.Get("cr.prize"))); foreach (FrameworkElement x in w.Children) { x.Margin = new Thickness(0, 0, 26, 12); } t.Children.Add(w);
            var foot = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Bottom, Height = 34 }; g.Children.Add(foot);
            if (!there) foot.Children.Add(new Btn(T.Get("cr.begin"), Look2.Main, delegate { CareerRaces.Ask(A, show, "rivals", "on", "--lang", lang); }));
            else if (won && !given) foot.Children.Add(new Btn(T.Get("cr.take"), Look2.Main, delegate { CareerRaces.Change(A, delegate (Answer b) { if (b == null) return; A.Say(T.Get("sea.gift")); show(b); }, "rivals", "claim", n.ToString(CultureInfo.InvariantCulture), "--lang", lang); }));
            else if (!won && n == next && ModTools.True(r, "on") && A.Game.State == GameState.Idle) foot.Children.Add(new Btn(T.Get("play"), Look2.Main, delegate { s.CloseAll(); A.ShowPlay(); A.Game.Play(); }));
            if (won && ms > 0) { var x = Ui.Label(string.Format(T.Get(tries == 1 ? "cr.first" : "cr.attempt"), RaceLook.Time(ms), tries), 13.5, Ui.Dim); x.Margin = new Thickness(foot.Children.Count > 0 ? 16 : 0, 0, 0, 0); foot.Children.Add(x); }
            else if (there && Js.Int(r, "brakes", 0) > 0) { var x = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(foot.Children.Count > 0 ? 24 : 0, 0, 0, 0) }; x.Children.Add(RaceLook.Bar(T.Get("cr.brakes"), Js.Int(r, "brakes", 0), 104)); x.Children.Add(RaceLook.Bar(T.Get("cr.corners"), Js.Int(r, "corners", 0), 104)); foot.Children.Add(x); }
            var map = RaceLook.Map(A.P, ModTools.Str(r, "track_label"), 128, 72); if (GamePics.Map(A.P, ModTools.Str(r, "track_label")) != null) { map.HorizontalAlignment = HorizontalAlignment.Right; map.VerticalAlignment = VerticalAlignment.Top; g.Children.Add(map); }
            return d;
        }
    }
}
