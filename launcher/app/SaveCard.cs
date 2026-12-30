// Save: a save at a glance. The one in the game is a card (who drives, levels, credits, cars, when it was played last, with the pictures the
// game drew of the cars in the garage); every other one, and each backup, is a row with its car. save_look.py reads them, nothing is written.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using Path = System.Windows.Shapes.Path;

namespace Gt5Launcher
{
    // What save_look.py says of one save.
    class SaveLook
    {
        public class Car { public string Name = ""; public int Pp; public BitmapSource Picture; }
        public bool Ok; public string Why = ""; public int Aspec, Bspec, Credits, Wins, Golds, Races, Garage, Day; public long Km; public bool Mod; public DateTime? Played;
        public BitmapSource Face; public readonly List<Car> Cars = new List<Car>();

        public static SaveLook Of(Dictionary<string, object> d, Hub A)
        {
            var l = new SaveLook(); if (d == null) { l.Why = "unread"; return l; }
            l.Why = ModTools.Str(d, "why"); l.Ok = l.Why == ""; if (!l.Ok) return l;
            l.Aspec = Js.Int(d, "aspec", 0); l.Bspec = Js.Int(d, "bspec", 0); l.Credits = Js.Int(d, "credits", 0); l.Wins = Js.Int(d, "wins", 0); l.Golds = Js.Int(d, "golds", 0); l.Races = Js.Int(d, "races", 0);
            l.Garage = Js.Int(d, "garage", 0); l.Day = Js.Int(d, "day", 0); l.Km = Js.Int(d, "km", 0); l.Mod = ModTools.True(d, "mod"); l.Face = Picture(ModTools.Str(d, "face"));
            DateTime t; if (DateTime.TryParse(ModTools.Str(d, "played"), CultureInfo.InvariantCulture, DateTimeStyles.None, out t)) l.Played = t;
            foreach (var c in ModTools.Rows(d, "cars"))
            {
                string n = ModTools.Str(c, "name"); if (T.Lang != "zh" && n == "") n = "#" + ModTools.Str(c, "id");
                string label = A.Cars.LabelOf(Js.Int(c, "code", 0));
                l.Cars.Add(new Car { Name = n, Pp = Js.Int(c, "pp", 0), Picture = Picture(ModTools.Str(c, "picture")) ?? (label == null ? null : GamePics.Car(A.P, label, Js.Int(c, "colour", -1))) });
            }
            return l;
        }
        public static BitmapSource Picture(string b64)
        {
            if (b64 == "") return null;
            try { using (var m = new MemoryStream(Convert.FromBase64String(b64))) { var f = BitmapDecoder.Create(m, BitmapCreateOptions.None, BitmapCacheOption.OnLoad).Frames[0]; f.Freeze(); return f; } } catch { return null; }
        }
        // "A-Spec 12  ·  1,240,000 Cr.  ·  43 cars"
        public string Line { get { return !Ok ? T.Get(Why == "nosave" ? "sv.empty" : "sv.i.unread") : PageMods.Under("A-Spec " + Aspec, Js.Money(Credits), CarsOf(Garage)); } }
        public static string CarsOf(int n) { return n == 1 ? T.Get("sl.car") : string.Format(T.Get("sl.cars"), n.ToString("N0", CultureInfo.CurrentCulture)); }
        // "Today 21:04", "Yesterday 21:04", or the date.
        public static string When(DateTime d)
        {
            int days = (int)(DateTime.Now.Date - d.Date).TotalDays; string t = d.ToString("t", CultureInfo.CurrentCulture);
            return days == 0 ? T.Get("sv.u.today") + " " + t : days == 1 ? T.Get("sl.yesterday") + " " + t : d.ToString("d", CultureInfo.CurrentCulture);
        }
    }

    // A car on a dark stage. The game's own picture of it is clear around the car; one that isn't fills the place as a photo.
    class Stage : Grid
    {
        const string Side = "M12,62 C10,52 16,47 34,44 C48,34 62,28 86,28 C108,28 122,36 134,44 C156,46 172,50 173,62 L160,62 A14,14 0 0 0 132,62 L58,62 A14,14 0 0 0 30,62 Z M50,44 L84,44 L84,34 C70,34 60,38 50,44 M92,44 L122,44 C114,37 104,34 92,34 Z M54,62 A10,10 0 1 1 34,62 A10,10 0 1 1 54,62 M156,62 A10,10 0 1 1 136,62 A10,10 0 1 1 156,62";
        static readonly Brush Light = Lit();
        static Brush Lit()
        {
            var b = new RadialGradientBrush { Center = new Point(0.5, 0.62), GradientOrigin = new Point(0.5, 0.62), RadiusX = 0.62, RadiusY = 0.72 };
            b.GradientStops.Add(new GradientStop(Ui.Rgb(0x4A5262), 0)); b.GradientStops.Add(new GradientStop(Ui.Rgb(0x2A2F3A), 0.55)); b.GradientStops.Add(new GradientStop(Ui.Rgb(0x15181E), 1)); b.Freeze(); return b;
        }
        static bool Clear(BitmapSource p) { try { var one = new byte[4]; new FormatConvertedBitmap(p, PixelFormats.Bgra32, null, 0).CopyPixels(new Int32Rect(1, 1, 1, 1), one, 4, 0); return one[3] < 250; } catch { return false; } }

        // low: room below a clear picture, for the car's name.
        public Stage(BitmapSource p, CornerRadius r, double low = 0)
        {
            IsHitTestVisible = false;
            Children.Add(new Border { Background = Light, CornerRadius = r });
            if (p == null) { Children.Add(new Path { Data = Geometry.Parse(Side), Fill = Ui.Off, Stretch = Stretch.Uniform, Margin = new Thickness(0, 8, 0, 8), HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }); SizeChanged += delegate { ((FrameworkElement)Children[1]).Width = ActualWidth * 0.62; }; return; }
            bool clear = Clear(p); var b = new Border { CornerRadius = r, Margin = new Thickness(0, clear ? -low : 0, 0, clear ? low : 0), Background = new ImageBrush(p) { Stretch = clear ? Stretch.Uniform : Stretch.UniformToFill } };
            RenderOptions.SetBitmapScalingMode(b.Background, BitmapScalingMode.HighQuality); Children.Add(b);
        }
    }

    // Who drives: the profile picture chosen in the game, else the first letter of the name.
    class Face : Border
    {
        public Face(BitmapSource p, string name, double size)
        {
            Width = Height = size; CornerRadius = new CornerRadius(size / 2); Background = Ui.Off; VerticalAlignment = VerticalAlignment.Center;
            if (p != null) { Background = new ImageBrush(p) { Stretch = Stretch.UniformToFill }; RenderOptions.SetBitmapScalingMode(Background, BitmapScalingMode.HighQuality); return; }
            var e = StringInfo.GetTextElementEnumerator(name.Trim()); var t = Ui.Bold(e.MoveNext() ? e.GetTextElement().ToUpper(CultureInfo.CurrentCulture) : "5", size * 0.44, Ui.Text); t.HorizontalAlignment = HorizontalAlignment.Center; Child = t;
        }
    }

    // A plain button that stands on a card.
    class CardBtn : Btn
    {
        public CardBtn(string s, Action a) : base(s, Look2.Plain, a) { }
        protected override void Look() { base.Look(); Background = over || mark ? Ui.Off : Ui.Hot; }
    }

    // The save in the game.
    class SaveCard : Border
    {
        const double High = 252;
        static FrameworkElement Fact(string label, string value, double size)
        {
            var p = new StackPanel { Margin = new Thickness(0, 0, 8, 0) }; var v = Ui.Bold(value, size, Ui.Text); v.FontFamily = Ui.Wide; p.Children.Add(v);
            var l = Ui.Label(label, 12.5, Ui.Dim); l.Margin = new Thickness(0, 1, 0, 0); p.Children.Add(l); return p;
        }
        static UniformGrid Three(params FrameworkElement[] e) { var g = new UniformGrid { Columns = e.Length, Rows = 1 }; foreach (var x in e) g.Children.Add(x); return g; }
        static string N(int v) { return v.ToString("N0", CultureInfo.CurrentCulture); }

        // cars: opens the garage. below: what can be done with the save.
        public SaveCard(SaveLook k, string player, string profile, Action cars, FrameworkElement below)
        {
            Background = Ui.Card; CornerRadius = new CornerRadius(10); Margin = new Thickness(0, 0, 0, 6);
            var all = new Grid(); all.RowDefinitions.Add(new RowDefinition { Height = new GridLength(High) }); all.RowDefinitions.Add(new RowDefinition { Height = new GridLength(80) });
            var top = new Grid(); top.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(448) }); top.ColumnDefinitions.Add(new ColumnDefinition()); all.Children.Add(top); Child = all;

            var stage = new Grid(); stage.Children.Add(new Stage(k.Cars.Count > 0 ? k.Cars[0].Picture : null, new CornerRadius(10, 0, 0, 0), 20)); top.Children.Add(stage);
            if (k.Cars.Count > 0)
            {
                var sign = new DockPanel { VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(18, 0, 18, 12) };
                if (k.Cars[0].Pp > 0) { var pp = Ui.Bold(k.Cars[0].Pp + " PP", 13, Ui.Dim); pp.Margin = new Thickness(12, 0, 0, 0); DockPanel.SetDock(pp, Dock.Right); sign.Children.Add(pp); }
                sign.Children.Add(Ui.Bold(k.Cars[0].Name, 14.5, Ui.Text)); stage.Children.Add(sign);
            }

            string name = player != "" ? player : profile;
            var who = new DockPanel(); var face = new Face(k.Face, name, 48); DockPanel.SetDock(face, Dock.Left); who.Children.Add(face);
            var words = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(14, 0, 0, 0) }; words.Children.Add(Ui.Bold(name, 20, Ui.Text));
            var when = Ui.Label(PageMods.Under(player != "" ? profile : "", k.Played.HasValue ? string.Format(T.Get("sl.played"), SaveLook.When(k.Played.Value)) : ""), 12.5, Ui.Dim); when.Margin = new Thickness(0, 2, 0, 0); words.Children.Add(when); who.Children.Add(words);
            var levels = Three(Fact(T.Get("cc.level"), N(k.Aspec), 30), Fact(T.Get("cc.blevel"), N(k.Bspec), 30)); levels.Margin = new Thickness(0, 16, 0, 0);
            var money = Ui.Bold(Js.Money(k.Credits), 19, Ui.Text); money.Margin = new Thickness(0, 14, 0, 0);
            var rest = Three(Fact(T.Get("cc.wins"), N(k.Wins), 15.5), Fact(T.Get("cc.golds"), N(k.Golds), 15.5), Fact(T.Get("sv.p.cars"), N(k.Garage), 15.5)); rest.Margin = new Thickness(0, 12, 0, 0);
            var info = new StackPanel { Margin = new Thickness(24, 20, 20, 0) }; foreach (var e in new FrameworkElement[] { who, levels, money, rest }) info.Children.Add(e);
            Grid.SetColumn(info, 1); top.Children.Add(info);

            var foot = new DockPanel { Margin = new Thickness(14, 0, 14, 0) }; Grid.SetRow(foot, 1); all.Children.Add(foot);
            DockPanel.SetDock(below, Dock.Right); foot.Children.Add(below);
            if (k.Cars.Count > 1) foot.Children.Add(new Others(k.Cars, cars) { HorizontalAlignment = HorizontalAlignment.Left }); else foot.Children.Add(new Grid());
        }

        // The cars driven most, after the one on the stage: a click opens the garage.
        class Others : Stop
        {
            public Others(List<SaveLook.Car> cars, Action open)
            {
                Say = T.Get("sv.p.cars"); Cursor = Cursors.Hand; Height = 62; Padding = new Thickness(0); CornerRadius = new CornerRadius(7); if (open != null) Click += open;
                var p = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(1.5) };
                for (int i = 1; i < cars.Count; i++) p.Children.Add(new Stage(cars[i].Picture, new CornerRadius(5)) { Width = 100, Height = 56, Margin = new Thickness(i == 1 ? 0 : 8, 0, 0, 0) });
                Child = p;
            }
            protected override void Look() { base.Look(); Opacity = over || mark ? 1 : 0.86; }
        }
    }

    // Another save, or a backup: its car, its name, what is in it.
    class SaveRow : Row
    {
        public SaveRow(SaveLook k, string name, string under, Value v) : base(name, under, v)
        {
            var g = (Grid)Child; var pic = (Border)g.Children[0]; pic.Visibility = Visibility.Visible; pic.Width = 116; pic.Height = 65; pic.Margin = new Thickness(0, 7, 16, 7); pic.Background = Ui.None;
            pic.Child = new Stage(k.Ok && k.Cars.Count > 0 ? k.Cars[0].Picture : null, new CornerRadius(5));
        }
    }
}
