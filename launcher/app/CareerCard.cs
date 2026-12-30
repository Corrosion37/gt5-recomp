// Mods > Career card: a picture of the player's career out of the save (career_card.py reads it, nothing is changed), to copy or to keep:
// 1200 x 630 for a link or a chat, 1080 x 1350 for a phone. The car's picture is the one the game drew of it in the garage.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;

namespace Gt5Launcher
{
    class Career
    {
        public string Name = "", Car = "", About = ""; public int Aspec, Bspec, Races, Wins, Golds, Cars, Got, Of; public long Km; public BitmapSource Picture;

        // On paper that is drawn (Art.cs: cardwide, cardtall; wip_v0102\deck1221\art\card.js): ink, red ink, and what is written small.
        static readonly Brush Ink = Solid(0x1D1B1B), Red = Solid(0xB93224), Small = Solid(0x5A5248);
        static readonly FontFamily Loud = new FontFamily("Impact, Segoe UI Black, Microsoft YaHei UI"), Plain = new FontFamily("Franklin Gothic Medium, Segoe UI, Microsoft YaHei UI");
        static Brush Solid(int c) { var b = new SolidColorBrush(Ui.Rgb(c)); b.Freeze(); return b; }

        // Text at a place, made smaller where it is too wide for it. y is its middle; where: 0 from x on, 0.5 around x, 1 up to x.
        static void Put(Canvas c, string s, double x, double y, double size, Brush b, FontFamily f, double room, double where = 0)
        {
            var t = new TextBlock { Text = s, FontSize = size, Foreground = b, FontFamily = f };
            var any = new Size(double.PositiveInfinity, double.PositiveInfinity); t.Measure(any);
            if (t.DesiredSize.Width > room) { t.FontSize = Math.Max(9, size * room / t.DesiredSize.Width); t.Measure(any); }
            Canvas.SetLeft(t, x - t.DesiredSize.Width * where); Canvas.SetTop(t, y - t.DesiredSize.Height / 2); c.Children.Add(t);
        }

        // The game's picture isn't quite clear around the car: what is nearly nothing becomes nothing, or its edge shows on the paper.
        public static BitmapSource Clear(BitmapSource s)
        {
            int w = s.PixelWidth, h = s.PixelHeight; var p = new byte[w * h * 4]; new FormatConvertedBitmap(s, PixelFormats.Bgra32, null, 0).CopyPixels(p, w * 4, 0);
            for (int i = 3; i < p.Length; i += 4) p[i] = (byte)Math.Max(0, (p[i] - 40) * 255 / 215);
            var b = BitmapSource.Create(w, h, 96, 96, PixelFormats.Bgra32, null, p, w * 4); b.Freeze(); return b;
        }

        // The car on its stage, its name on the sign.
        void Stage(Canvas c, Rect car, double nameX, double nameY, double size, double room)
        {
            FrameworkElement i; double x = car.X, y = car.Y;
            if (Picture == null)
            {
                // No picture of it yet: a car from the side, painted red.
                i = new System.Windows.Shapes.Path { Data = Geometry.Parse("M12,62 C10,52 16,47 34,44 C48,34 62,28 86,28 C108,28 122,36 134,44 C156,46 172,50 173,62 L160,62 A14,14 0 0 0 132,62 L58,62 A14,14 0 0 0 30,62 Z M50,44 L84,44 L84,34 C70,34 60,38 50,44 M92,44 L122,44 C114,37 104,34 92,34 Z M54,62 A10,10 0 1 1 34,62 A10,10 0 1 1 54,62 M156,62 A10,10 0 1 1 136,62 A10,10 0 1 1 156,62"), Fill = Red,
                    Stroke = Ink, StrokeThickness = 4, StrokeLineJoin = PenLineJoin.Round, Stretch = Stretch.Uniform, Width = car.Width * 0.74, Height = car.Height * 0.74 };
                x += car.Width * 0.13; y += car.Height * 0.2;
            }
            else
            {
                // Around the car the game's picture is clear. Where it isn't, it hangs there as a photo with a white edge.
                var one = new byte[4]; new FormatConvertedBitmap(Picture, PixelFormats.Bgra32, null, 0).CopyPixels(new Int32Rect(1, 1, 1, 1), one, 4, 0);
                var p = new Image { Source = one[3] > 250 ? Picture : Clear(Picture), Stretch = Stretch.Uniform }; RenderOptions.SetBitmapScalingMode(p, BitmapScalingMode.HighQuality);
                if (one[3] > 250) { i = new Border { Child = p, BorderBrush = Solid(0xF3E9D1), BorderThickness = new Thickness(size * 0.3), Width = car.Width * 0.84 }; x += car.Width * 0.08; }
                else { i = p; i.Width = car.Width; i.Height = car.Height; }
            }
            Canvas.SetLeft(i, x); Canvas.SetTop(i, y); c.Children.Add(i);
            Put(c, Car, nameX, nameY, size, Ink, Loud, room, 0.5); Put(c, About, nameX, nameY + size * 1.12, size * 0.6, Small, Plain, room, 0.5);
        }
        public static string Distance(long km, string unit)
        {
            bool mi = unit == "mph" || (unit != "kmh" && !RegionInfo.CurrentRegion.IsMetric);
            return (mi ? (long)Math.Round(km * 0.621371) : km).ToString("N0", CultureInfo.CurrentCulture) + " " + T.Get(mi ? "cc.mi" : "unit.km");
        }
        public BitmapSource Draw(bool tall, string unit)
        {
            double w = tall ? 1080 : 1200, h = tall ? 1350 : 630; var c = new Canvas { Width = w, Height = h, Background = Art.Whole(tall ? "cardtall" : "cardwide") };
            var stats = new List<string[]> { new[] { T.Get("cc.wins"), N(Wins) }, new[] { T.Get("cc.golds"), N(Golds) } };
            stats.Add(Of > 0 ? new[] { T.Get("sv.trophies"), Got + " / " + Of } : new[] { T.Get("cc.races"), N(Races) });
            stats.Add(new[] { T.Get("sv.p.cars"), N(Cars) }); stats.Add(new[] { T.Get("cc.road"), Distance(Km, unit) });
            stats.Add(new[] { T.Get("cc.blevel"), N(Bspec) });
            string who = Name == "" ? "GT5 Recomp" : Name;
            if (tall)
            {
                Stage(c, new Rect(10, -44, 1060, 596.25), 540, 582, 46, 900);
                Put(c, who, 64, 820, 84, Ink, Loud, 640); if (Name != "") Put(c, "GT5 Recomp", 68, 898, 34, Small, Plain, 400);
                Put(c, N(Aspec), 880, 866, 150, Ink, Loud, 180, 0.5); Put(c, T.Get("cc.level"), 736, 962, 28, Red, Plain, 400, 1);
            }
            else
            {
                Stage(c, new Rect(566, 58, 675, 379.7), 903, 473, 38, 480);
                Put(c, who, 44, 62, 58, Ink, Loud, 510); if (Name != "") Put(c, "GT5 Recomp", 290, 268, 24, Small, Plain, 260);
                Put(c, N(Aspec), 166, 225, 118, Ink, Loud, 140, 0.5); Put(c, T.Get("cc.level"), 290, 224, 32, Red, Plain, 260);
            }
            // The boxes: the middles of their columns and rows.
            double[] mx = tall ? new[] { 217.0, 540, 862 } : new[] { 128.0, 297, 466 }, my = tall ? new[] { 1046.0, 1206 } : new[] { 384.0, 498 };
            double small = tall ? 29 : 18, large = tall ? 60 : 42, room = tall ? 280 : 150, down = tall ? 56 : 40;
            for (int i = 0; i < stats.Count; i++)
            {
                Put(c, stats[i][0], mx[i % 3], my[i / 3], small, Small, Plain, room, 0.5); Put(c, stats[i][1], mx[i % 3], my[i / 3] + down, large, Ink, Loud, room, 0.5);
            }
            var size = new Size(w, h); c.Measure(size); c.Arrange(new Rect(size)); c.UpdateLayout();
            var b = new RenderTargetBitmap((int)w, (int)h, 96, 96, PixelFormats.Pbgra32); b.Render(c); b.Freeze(); return b;
        }
        static string N(int v) { return v.ToString("N0", CultureInfo.CurrentCulture); }
    }

    static class CareerCard
    {
        public static BitmapSource Read(string b64)
        {
            if (b64 == "") return null;
            try { using (var m = new MemoryStream(Convert.FromBase64String(b64))) { var d = BitmapDecoder.Create(m, BitmapCreateOptions.None, BitmapCacheOption.OnLoad); d.Frames[0].Freeze(); return d.Frames[0]; } } catch { return null; }
        }
        static byte[] Png(BitmapSource b) { var e = new PngBitmapEncoder(); e.Frames.Add(BitmapFrame.Create(b)); using (var m = new MemoryStream()) { e.Save(m); return m.ToArray(); } }

        public static void Open(Shell s)
        {
            var body = new Grid(); body.Children.Add(new Nothing("...", null)); bool open = true;
            s.Sheet2(T.Get("cc.title"), body, 760, 620, delegate { open = false; });
            s.A.Saves.Ask("career_card.py", new[] { "read" }, delegate (Answer a)
            {
                if (!open) return; body.Children.Clear();
                if (a.Ok) body.Children.Add(Inside(s, a.R, delegate { return open; })); else body.Children.Add(new Nothing(a.Why == "look" ? T.Get("sv.none") : SaveWork.Line(a), null));
                s.Settle();
            });
        }
        static FrameworkElement Inside(Shell s, Dictionary<string, object> r, Func<bool> here)
        {
            var A = s.A; var cars = ModTools.Rows(r, "cars"); string unit = A.S.Get("GT5_UNIT_SPEED"); bool tall = false; int turn = 0; BitmapSource now = null;
            var c = new Career { Name = A.S.Get("PS3_USER_NAME").Trim(), Aspec = Js.Int(r, "aspec", 0), Bspec = Js.Int(r, "bspec", 0), Races = Js.Int(r, "races", 0), Wins = Js.Int(r, "wins", 0), Golds = Js.Int(r, "golds", 0), Cars = Js.Int(r, "garage", 0),
                                 Km = Js.Int(r, "km", 0), Picture = Read(ModTools.Str(r, "picture")) };
            try { var set = TrophySet.Load(A.P, T.Lang, false); if (set != null) { c.Of = set.List.Count; c.Got = set.List.FindAll(delegate (Trophy t) { return t.Earned; }).Count; } } catch { }
            var names = cars.ConvertAll(delegate (Dictionary<string, object> x) { string n = ModTools.Str(x, "name"); return T.Lang == "zh" || n != "" ? n : "#" + ModTools.Str(x, "id"); }).ToArray();
            Action<int> car = delegate (int i)
            {
                if (i < 0 || i >= cars.Count) return; int year = Js.Int(cars[i], "year", 0), pp = Js.Int(cars[i], "pp", 0); var l = new List<string>();
                c.Car = names[i]; if (ModTools.Str(cars[i], "maker") != "") l.Add(ModTools.Str(cars[i], "maker")); if (year > 0) l.Add(year.ToString()); if (pp > 0) l.Add(pp + " PP"); c.About = string.Join("  ·  ", l.ToArray());
            };
            var see = new Image { Stretch = Stretch.Uniform }; var edge = new Border { Child = see, BorderBrush = Ui.Off, BorderThickness = new Thickness(1), HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(12, 0, 12, 14) }; RenderOptions.SetBitmapScalingMode(see, BitmapScalingMode.HighQuality);
            Action draw = delegate { now = c.Draw(tall, unit); see.Source = now; };
            car(0); draw();
            var rows = new RowList { Margin = new Thickness(12, 0, 12, 0) };
            if (cars.Count > 1)
            {
                var pick = new Drop(names, 0, ""); rows.Add(T.Get("cc.car"), null, pick);
                pick.Changed += delegate (int i)
                {
                    int mine = ++turn; car(i);
                    A.Saves.Ask("career_card.py", new[] { "picture", "--id", ModTools.Str(cars[i], "id") }, delegate (Answer a) { if (mine != turn || !here()) return; c.Picture = a.Ok ? Read(ModTools.Str(a.R, "picture")) : null; draw(); });
                };
            }
            var name = new Field(c.Name, "", 24); name.Typed += delegate (string t) { c.Name = t.Trim(); draw(); }; rows.Add(T.Get("on.name"), null, new FieldValue(name, Ui.Col));
            var shape = new Segments(new[] { T.Get("cc.wide"), T.Get("cc.tall") }, 0); shape.Changed += delegate (int i) { tall = i == 1; draw(); }; rows.Add(T.Get("cc.shape"), null, shape);
            var copy = new Btn(T.Get("b.copy"), Look2.Plain, delegate { if (Outside.Copy(now, Png(now))) s.Say(T.Get("copied")); });
            var save = new Btn(T.Get("b.save"), Look2.Main, delegate
            {
                string d = A.S.Get("GT5_SHOT_DIR").Trim(), file = System.IO.Path.Combine(A.P.Gt5, d == "" ? "screenshots" : d, "cards", "career_" + DateTime.Now.ToString("yyyy-MM-dd_HH-mm-ss", CultureInfo.InvariantCulture) + ".png");
                if (A.Look && !A.Writes) return;
                try { Directory.CreateDirectory(System.IO.Path.GetDirectoryName(file)); File.WriteAllBytes(file, Png(now)); Files2.Show(file); } catch (Exception e) { s.Say(e.Message); }
            }) { Margin = new Thickness(12, 0, 0, 0) };
            var foot = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 16, 12, 0) }; foot.Children.Add(copy); foot.Children.Add(save);
            var g = new DockPanel(); DockPanel.SetDock(foot, Dock.Bottom); DockPanel.SetDock(rows, Dock.Bottom); g.Children.Add(foot); g.Children.Add(rows); g.Children.Add(edge); return g;
        }
    }
}
