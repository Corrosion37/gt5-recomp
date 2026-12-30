// The people of the page Online: a round letter for each, the seats of a party, and the row of someone in it.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Shapes;

namespace Gt5Launcher
{
    static class People
    {
        static readonly int[] tones = { 0x3E5170, 0x6B4A55, 0x40634F, 0x6B5B3C, 0x54497A, 0x36606A, 0x74503F, 0x55633F };
        // Always the same colour for the same name.
        static Brush Tone(string name)
        {
            uint h = 2166136261; foreach (char c in name) h = (h ^ c) * 16777619; h ^= h >> 15; h *= 0x85EBCA6B; h ^= h >> 13; int v = tones[h % (uint)tones.Length];
            var b = new SolidColorBrush(Color.FromRgb((byte)(v >> 16), (byte)(v >> 8), (byte)v)); b.Freeze(); return b;
        }
        // name "": someone who doesn't show it.
        public static FrameworkElement One(string name, double size)
        {
            var f = new Border { Width = size, Height = size, CornerRadius = new CornerRadius(size / 2), Background = name == "" ? Ui.Off : Tone(name), VerticalAlignment = VerticalAlignment.Center };
            var e = StringInfo.GetTextElementEnumerator(name.Trim()); bool any = e.MoveNext();
            var t = Ui.Bold(any ? e.GetTextElement().ToUpper(CultureInfo.CurrentCulture) : "?", size * 0.44, any ? Ui.Text : Ui.Dim); t.HorizontalAlignment = HorizontalAlignment.Center; f.Child = t; return f;
        }
        public static FrameworkElement Seat(double size) { return new Ellipse { Width = size, Height = size, Stroke = Ui.Off, StrokeThickness = 1.5, VerticalAlignment = VerticalAlignment.Center }; }

        // Who is there, one over the edge of the other, and "3 / 8".
        public static FrameworkElement Seats(IList<string> who, int slots, double size, int most)
        {
            var p = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center }; int shown = who.Count > most ? most - 1 : who.Count;
            for (int i = 0; i < shown; i++)     // a rim in the page's colour keeps them apart
                p.Children.Add(new Border { Child = One(who[i], size), Background = Ui.Bg, CornerRadius = new CornerRadius(size / 2 + 2), Padding = new Thickness(2), Margin = new Thickness(i == 0 ? 0 : -size * 0.32, 0, 0, 0) });
            string n = slots > 0 ? who.Count + " / " + slots : shown < who.Count ? "+" + (who.Count - shown) : "";
            if (n != "") { var t = Ui.Label(n, 13, Ui.Dim); t.Margin = new Thickness(8, 0, 0, 0); p.Children.Add(t); }
            return p;
        }
        // One seat taken, the others free.
        public static FrameworkElement Table(string me, int seats, double size)
        {
            var p = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Center };
            for (int i = 0; i < seats; i++) { var e = i == 0 ? One(me, size) : Seat(size); e.Margin = new Thickness(5, 0, 5, 0); p.Children.Add(e); }
            return p;
        }
    }

    // Something to look at, left of a row's value.
    class Beside : Value
    {
        readonly Value inner;
        public Beside(FrameworkElement look, Value inner)
        {
            this.inner = inner; var p = new StackPanel { Orientation = Orientation.Horizontal }; p.Children.Add(look); p.Children.Add(inner); Child = p;
        }
        public override void Mark(bool on) { inner.Mark(on); }
        public override bool On(NavKey k) { return inner.On(k); }
        public override string Says { get { return inner.Says; } }
    }

    // Someone in a party.
    class PersonRow : Row
    {
        public PersonRow(string name, string under, Value v) : base(name, under == "" ? null : under, v)
        {
            MinHeight = 64; var pic = (Border)((Grid)Child).Children[0]; pic.Visibility = Visibility.Visible; pic.Width = pic.Height = 40; pic.Margin = new Thickness(0, 6, 14, 6); pic.Background = Ui.None; pic.Child = People.One(name, 40);
        }
    }
}
