// The rows of the pages Downloads and Installed: each with its picture (a card's own, the preview that came with a mod, or its first letter),
// and the two big mods to download as wide cards.
using System;
using System.Collections.Generic;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    class ArtRow : Row
    {
        // art: a card's picture; file: a picture of the mod's own; else the first letter.
        public ArtRow(string name, string under, Value v, string art, string file, Visual where) : base(name, string.IsNullOrEmpty(under) ? null : under, v)
        {
            var pic = (Border)((Grid)Child).Children[0]; pic.Visibility = Visibility.Visible; pic.Margin = new Thickness(0, 7, 16, 7); MinHeight = 66;
            var p = file == null ? null : Read(file);
            if (p != null) { pic.Background = new ImageBrush(p) { Stretch = Stretch.UniformToFill }; RenderOptions.SetBitmapScalingMode(pic.Background, BitmapScalingMode.HighQuality); }
            else if (art != null && Art.Has(art)) pic.Background = Art.Brush(art, 92, where);
            else { var l = People.One(name, 34); l.HorizontalAlignment = HorizontalAlignment.Center; pic.Child = l; }
            if (Under != null) { Under.TextWrapping = TextWrapping.Wrap; Under.MaxHeight = 34; }
        }
        static BitmapSource Read(string file)
        {
            try { using (var m = new MemoryStream(File.ReadAllBytes(file))) { var i = new BitmapImage(); i.BeginInit(); i.CacheOption = BitmapCacheOption.OnLoad; i.DecodePixelWidth = 184; i.StreamSource = m; i.EndInit(); i.Freeze(); return i; } }
            catch { return null; }
        }
        public static string Preview(string dir)
        {
            foreach (string n in new[] { "preview.png", "preview.jpg", "preview.jpeg" }) { string f = Path.Combine(dir, n); if (File.Exists(f)) return f; }
            return null;
        }
        // The card whose window made it.
        public static string ArtOf(ModInfo m)
        {
            switch (m.Folder.ToLowerInvariant())
            {
                case "car-stats": return "carstats"; case "engine-swap": return "engines"; case "event-changes": return "events"; case "shuffled-career": return "shuffle"; case "real-prices": return "newgame";
            }
            return m.Folder.StartsWith("race-", StringComparison.OrdinalIgnoreCase) ? "races" : m.Folder.StartsWith("livery", StringComparison.OrdinalIgnoreCase) ? "livery" : null;
        }
    }

    // A mod to download: its picture, what it brings, and one button.
    class BigCard : Border
    {
        public BigCard(string art, string name, string line, string by, string[] brings, FrameworkElement end, Visual where)
        {
            CornerRadius = new CornerRadius(9); Background = Ui.Card; Margin = new Thickness(-1, 2, -1, 14); Height = 162;
            var g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(288) }); g.ColumnDefinitions.Add(new ColumnDefinition());
            g.Children.Add(new Border { CornerRadius = new CornerRadius(9, 0, 0, 9), Background = Art.Brush(art, 288, where) });
            var r = new Grid { Margin = new Thickness(22, 16, 16, 14) }; Grid.SetColumn(r, 1); g.Children.Add(r);
            var p = new StackPanel(); r.Children.Add(p); p.Children.Add(Ui.Bold(name, 18, Ui.Text));
            var l = Ui.Label(line, 14, Ui.Text); l.Margin = new Thickness(0, 5, 0, 0); p.Children.Add(l);
            var w = new WrapPanel { Margin = new Thickness(0, 11, 0, 0) };
            foreach (string b in brings) w.Children.Add(new Border { Height = 26, CornerRadius = new CornerRadius(6), Background = Ui.Hot, Padding = new Thickness(10, 0, 10, 1), Margin = new Thickness(0, 0, 7, 7), Child = Ui.Label(b, 12.5, Ui.Text) });
            p.Children.Add(w);
            var u = Ui.Label(by, 12.5, Ui.Dim); u.VerticalAlignment = VerticalAlignment.Bottom; u.Margin = new Thickness(0, 0, 0, 7); r.Children.Add(u);
            end.HorizontalAlignment = HorizontalAlignment.Right; end.VerticalAlignment = VerticalAlignment.Bottom; r.Children.Add(end);
            Child = g;
        }
    }
}
