// GT5 Course Maker: --screenshot: the window in its states, drawn off screen: no window opens, nothing of the player's is read or kept.
using System;
using System.Collections.Generic;
using System.IO;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Gt5CourseMaker
{
    static class Shots
    {
        static string dir, only; static Shell sh; static int n; static double W = 1440, H = 880;
        static bool Want(string name) { n++; return only == null || (n.ToString("00") + "_" + name).Contains(only); }
        static void Settle() { sh.Measure(new Size(W, H)); sh.Arrange(new Rect(0, 0, W, H)); sh.UpdateLayout(); sh.Dispatcher.Invoke(DispatcherPriority.Background, new Action(delegate { })); sh.UpdateLayout(); }
        static void Take(string name) { Take(name, 1); }
        static void Take(string name, double k)
        {
            if (sh.Editing && sh.Ed.Shown > 0) { Settle(); sh.Ed.View.Now(k); } Settle(); var b = new RenderTargetBitmap((int)(W * k), (int)(H * k), 96 * k, 96 * k, PixelFormats.Pbgra32); b.Render(sh); using (var s = File.Create(Path.Combine(dir, n.ToString("00") + "_" + name + ".png"))) { var e = new PngBitmapEncoder(); e.Frames.Add(BitmapFrame.Create(b)); e.Save(s); }
        }
        // A line as a hand draws it.
        static List<double[]> Hand(double size) { var p = new[] { new[] { -0.9, -0.62 }, new[] { 0.35, -0.66 }, new[] { 0.98, -0.42 }, new[] { 0.72, -0.05 }, new[] { 0.98, 0.35 }, new[] { 0.62, 0.66 }, new[] { 0.28, 0.32 }, new[] { 0.02, 0.05 }, new[] { -0.22, 0.36 }, new[] { -0.02, 0.7 }, new[] { -0.55, 0.72 }, new[] { -0.7, 0.25 }, new[] { -1.02, 0.02 } }; return Curve(p, size, 0.006); }
        static List<double[]> Curve(double[][] p, double size, double shake)
        {
            var l = new List<double[]>(); int m = p.Length; var r = new Rng(3); for (int i = 0; i < m; i++) { double[] a = p[(i + m - 1) % m], b = p[i], c = p[(i + 1) % m], d = p[(i + 2) % m]; for (int j = 0; j < 14; j++) { double t = j / 14.0, u = t * t, v = u * t; var q = new double[2]; for (int k = 0; k < 2; k++) q[k] = (0.5 * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * u + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * v) + r.Range(-shake, shake)) * size; l.Add(q); } } return l;
        }
        public static void Run(string to, string what)
        {
            dir = to; only = what; Directory.CreateDirectory(dir); Fresh(); if (Want("start")) { sh.First.Show(Mine(), new List<Kept>()); Take("start"); }
            Fresh(); sh.New(); Settle(); sh.Ed.Map.Fit(); if (Want("draw_empty")) Take("draw_empty");
            var hand = Hand(640); if (Want("draw_line")) { sh.Ed.Map.Demo(hand.GetRange(0, 128)); Take("draw_line"); sh.Ed.Map.Demo(null); }
            sh.Ed.Map.Line(hand, true); sh.D.Set(delegate(TrackProject p) { p.Title = "Monte Rosso"; }, null); Settle(); sh.Ed.Map.Fit(); sh.Ed.View.Whole(true); sh.Quiet(); if (Want("shape")) Take("shape");
            int id = 0; foreach (var q in sh.D.L.Parts) if (q.Arc && Math.Abs(q.Turn) > 1.2) { id = q.Id; break; } if (Want("corner")) { sh.Ed.Map.Choose(id); sh.Ed.View.GoTo(sh.D.L.Apex(id), 210, true); Take("corner"); sh.Ed.Map.Choose(-1); }
            if (Want("width")) { sh.Ed.Use(Tool.Width); Over(0.42); sh.Ed.View.GoTo(sh.D.L.Length * 0.42, 150, true); Take("width"); }
            if (Want("hills")) { sh.D.Raise(sh.D.L.Length * 0.55, 34, 420); sh.Ed.Use(Tool.Hills); Over(0.55); sh.Ed.View.GoTo(sh.D.L.Length * 0.55, 420, true); Take("hills"); }
            if (Want("pieces")) { sh.Ed.Use(Tool.Piece); sh.Ed.Carry(Piece.All[1]); sh.Ed.Map.DemoPiece(0.53); sh.Ed.View.Whole(true); Take("pieces"); sh.Ed.Map.DemoPiece(-1); }
            Over(-1); sh.Ed.Use(Tool.Shape); if (Want("ride")) { sh.Ed.Show(2); Settle(); sh.Ed.View.RideTo(0.31); Take("ride"); sh.Ed.View.StopRide(); sh.Ed.Show(1); }
            if (Want("big3d")) { sh.Ed.Show(2); Settle(); sh.Ed.View.GoTo(sh.D.L.Line, 130, true); Take("big3d"); sh.Ed.Show(1); }
            if (Want("map")) { sh.Ed.Show(0); Settle(); sh.Ed.Map.Fit(); Take("map"); sh.Ed.Show(1); Settle(); sh.Ed.Map.Fit(); }
            if (only == "lands") foreach (var t in Theme.Ready) { Fresh(); sh.New(); var at = t; sh.D.Set(delegate(TrackProject p) { p.Theme = at.Code; }, null); sh.D.Use(Lines.Dice(20261230, t.Sea ? 1.6 : 4.5, 0.5), t, "", 5); Settle(); sh.Ed.Map.Fit(); sh.Ed.View.Whole(true); Take("lands_" + t.Code); sh.Ed.Show(2); Settle(); sh.Ed.View.RideTo(0.2); Take("lands_" + t.Code + "_ride"); sh.Ed.View.StopRide(); sh.Ed.Show(1); }
            if (Want("places")) { sh.Places(); Take("places"); sh.Close(); }
            if (Want("evening")) { sh.D.Set(delegate(TrackProject p) { p.Theme = Theme.Usable("eifel").Code; p.StartMinutes = 18 * 60; }, null); sh.Ed.View.GoTo(sh.D.L.Length * 0.2, 170, true); Take("evening"); }
            if (Want("wet")) { sh.D.Set(delegate(TrackProject p) { p.Theme = "liege"; p.StartMinutes = 13 * 60; p.Weather = 2; }, null); sh.Ed.View.RideTo(0.5); Take("wet"); sh.Ed.View.StopRide(); } sh.D.Set(delegate(TrackProject p) { p.Theme = "toscana"; p.StartMinutes = 14 * 60; p.Weather = 1; }, null);
            if (Want("oneway")) { var part = hand.GetRange(0, hand.Count * 2 / 3); sh.Ed.Map.OneWay = true; sh.Ed.Map.Line(part, false); Settle(); sh.Ed.Map.Fit(); sh.Ed.View.GoTo(sh.D.R.GoalDistance - 25, 130, true); Take("oneway"); sh.Ed.Map.OneWay = false; sh.D.Undo(); Settle(); sh.Ed.Map.Fit(); }
            if (Want("live")) { var w = sh.Ed.View.W.Now; double x, y, z, a, b, c, k; w.On(w.Length * 0.12, 1, out x, out y, out z, out a, out b, out c, out k); double hd = Math.Atan2(c, a) * 180 / Math.PI; sh.Ed.Game(S.Get("live.there"), true); sh.Ed.LiveText(S.Get("live.stop")); sh.Ed.CarAt(new[] { x, -z, -hd }, new[] { x, y, z, hd }); sh.Ed.View.GoTo(sh.D.L.Length * 0.12, 260, true); Take("live"); sh.Ed.Game(null, false); sh.Ed.LiveText(S.Get("ed.live")); sh.Ed.CarAt(null, null); }
            if (Want("save")) { sh.SaveToGame(); Take("save"); sh.Close(); }
            if (Want("real")) { new RealBox(sh).Show(); Take("real"); sh.Close(); }
            if (Want("dice")) { new DiceBox(sh).With(20261230).Show(); Take("dice"); sh.Close(); }
            if (Want("picture")) { new PictureBox2(sh).Show(Ui.Art("draw.jpg"), ""); Take("picture"); sh.Close(); }
            if (Want("keys")) { sh.KeysBox(); Take("keys"); sh.Close(); }
            if (Want("ask")) { sh.Ask(S.Get("bin.title"), string.Format(S.Get("bin.text"), "Monte Rosso"), new[] { S.Get("btn.delete"), S.Get("btn.cancel") }, 1, null); Take("ask"); sh.Close(); }
            if (Want("small")) { W = 1000; H = 620; Settle(); sh.Ed.Map.Fit(); sh.Ed.View.Whole(true); Take("small"); sh.Home(); sh.First.Show(Mine(), new List<Kept>()); n++; Take("small_start"); sh.KeysBox(); Take("small_keys"); sh.Close(); sh.Places(); Take("small_places"); sh.Close(); new RealBox(sh).Show(); Take("small_real"); sh.Close(); new SaveBox(sh).Show(); Take("small_save"); sh.Close(); W = 1440; H = 880; }
            else n++; if (Want("dpi150")) { if (!sh.Editing) { Fresh(); sh.New(); Settle(); sh.Ed.Map.Line(hand, true); Settle(); sh.Ed.Map.Fit(); } W = 1280; H = 720; Settle(); sh.Ed.Map.Fit(); sh.Ed.View.Whole(true); Take("dpi150", 1.5); }
            foreach (var t in Theme.All)                          // a track from a scenery that can't be built in yet is changed
                if (Want("moved") && Units.Of(t.Template) == null)
                {
                    W = 1000; H = 620; Fresh(); var d = new Doc(); d.Use(Lines.Dice(77, 4, 0.5), Theme.All[0], "Monte Rosso", 5); var p = d.P.Clone(); p.Road = d.R.Copy(); p.Road.TemplateCode = t.Template; p.Road.Edited = false;
                    sh.D.Open(p, null); sh.Edit(); Settle(); int at = sh.D.S.Nodes[3].Id; sh.D.Reshape(delegate(Shape c) { c.Find(at).X += 20; }, at, true, null); Settle(); Take("moved"); break;
                }
        }
        static void Fresh() { sh = new Shell(new Prefs(null)); Settle(); }
        static void Over(double part) { double s = part < 0 ? -1 : part * sh.D.L.Length; sh.Ed.Map.Over = s; sh.Ed.Hills.Over = s; sh.Ed.Map.InvalidateVisual(); sh.Ed.Hills.InvalidateVisual(); }
        static List<Kept> Mine()
        {
            var l = new List<Kept>(); string[] names = { "Monte Rosso", "Night Loop", "Old Harbour", "Pine Ridge", "Sunday Drive" }; for (int i = 0; i < 5; i++) { var d = new Doc(); d.Use(Lines.Dice((uint)(40 + i * 13), 3 + i, 0.3 + i * 0.12), Theme.All[i % 5], names[i], 5); l.Add(new Kept { File = "x", Title = names[i], P = d.P }); } return l;
        }
    }
}
