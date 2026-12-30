// GT5 Course Maker: the window between a picture of a map and a road: what was found is drawn over the picture; a click on the
// picture says where the road is when it isn't that; one slider sets how long the lap is.
using System;
using System.Collections.Generic;
using System.IO;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5CourseMaker
{
    class PictureBox2
    {
        // The picture with the line found on it.
        class Paper : FrameworkElement
        {
            public BitmapSource B; public List<double[]> Line; public bool Closed, Busy; public event Action<double, double> Point; public double Wide = 1;
            public Paper() { Cursor = Cursors.Cross; ClipToBounds = true; }
            double K { get { return B == null ? 1 : Math.Min(ActualWidth / B.PixelWidth, ActualHeight / B.PixelHeight); } }
            protected override void OnMouseLeftButtonDown(MouseButtonEventArgs e) { if (B == null || Point == null) return; var p = e.GetPosition(this); double k = K, x = (p.X - (ActualWidth - B.PixelWidth * k) / 2) / k, y = (p.Y - (ActualHeight - B.PixelHeight * k) / 2) / k; if (x >= 0 && y >= 0 && x < B.PixelWidth && y < B.PixelHeight) Point(x, y); }
            protected override void OnRender(DrawingContext g)
            {
                g.DrawRoundedRectangle(Ui.Fix(Ui.Rgb(0x0D0C0B)), null, new Rect(0, 0, ActualWidth, ActualHeight), 8, 8); if (B == null) return; double k = K, ox = (ActualWidth - B.PixelWidth * k) / 2, oy = (ActualHeight - B.PixelHeight * k) / 2; g.PushOpacity(Line == null ? 1 : 0.62); g.DrawImage(B, new Rect(ox, oy, B.PixelWidth * k, B.PixelHeight * k)); g.Pop(); if (Line == null || Line.Count < 3) return;
                var s = new StreamGeometry(); using (var c = s.Open()) { c.BeginFigure(new Point(ox + Line[0][0] * k, oy + Line[0][1] * k), false, Closed); for (int i = 1; i < Line.Count; i++) c.LineTo(new Point(ox + Line[i][0] * k, oy + Line[i][1] * k), true, true); } s.Freeze(); g.DrawGeometry(null, new Pen(Ui.Black, 9) { LineJoin = PenLineJoin.Round }, s); g.DrawGeometry(null, new Pen(Ui.White, 6.5) { LineJoin = PenLineJoin.Round }, s); g.DrawGeometry(null, new Pen(Ui.Red, 4) { LineJoin = PenLineJoin.Round }, s);
            }
        }

        readonly Shell sh; readonly Card card; readonly Paper paper = new Paper { Width = 700, Height = 470 }; readonly Slide km; readonly TextBlock kmText, note; readonly Btn take, over; BitmapSource small; byte[] dots; int w, h, turn; Tracer.Found found; string title = "";
        const int Most = 720;
        public PictureBox2(Shell s)
        {
            sh = s; card = sh.Box(S.Get("way.picture"), 1040); var g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); g.ColumnDefinitions.Add(new ColumnDefinition()); card.In.Children.Add(g); g.Children.Add(paper); var r = new StackPanel { Margin = new Thickness(26, 4, 0, 0) }; Grid.SetColumn(r, 1); g.Children.Add(r);
            note = Ui.Label("", 14, Ui.Text); note.TextWrapping = TextWrapping.Wrap; note.LineHeight = 21; note.Margin = new Thickness(0, 0, 0, 20); note.MinHeight = 42; r.Children.Add(note); var hd = new DockPanel(); kmText = Ui.Bold("", 14, Ui.White); DockPanel.SetDock(kmText, Dock.Right); hd.Children.Add(kmText); hd.Children.Add(Ui.Bold(S.Get("card.length"), 14, Ui.Text)); r.Children.Add(hd); km = new Slide(S.Get("card.length")) { Value = Math.Log(4500.0 / 1500) / Math.Log(8) }; r.Children.Add(km); km.Moved += delegate { Say(); };
            take = new Btn("check", S.Get("dice.take"), Kind.Red) { Height = 46, Margin = new Thickness(0, 26, 0, 0) }; take.Click += Take; r.Children.Add(take); over = new Btn("draw", S.Get("pic.over"), Kind.Quiet) { Background = Ui.Hot, Height = 46, Margin = new Thickness(0, 10, 0, 0) }; over.Click += Over; r.Children.Add(over); var other = new Btn("picture", S.Get("pic.other"), Kind.Bare) { Height = 40, Margin = new Thickness(0, 10, 0, 0) }; other.Click += delegate { string f = sh.AskPicture(); if (f != null) Show(f); }; r.Children.Add(other);
            paper.Point += delegate(double x, double y) { Find((int)x, (int)y); };
        }
        double Metres { get { return 1500 * Math.Pow(8, km.Value); } }
        void Say() { kmText.Text = "≈ " + Math.Round(Metres / 1000, 1).ToString("0.0") + " " + S.Get("unit.km"); }
        public void Show(string file)
        {
            BitmapSource b; try { var i = new BitmapImage(); using (var s = new MemoryStream(File.ReadAllBytes(file))) { i.BeginInit(); i.CacheOption = BitmapCacheOption.OnLoad; i.CreateOptions = BitmapCreateOptions.IgnoreColorProfile; i.StreamSource = s; i.EndInit(); } b = i; } catch { sh.Trouble(string.Format(S.Get("err.open"), Path.GetFileName(file), S.Get("pic.bad"))); return; } Show(b, "");
        }
        public void Show(BitmapSource b, string name)
        {
            title = name; double k = Math.Min(1, Most / (double)Math.Max(b.PixelWidth, b.PixelHeight)); BitmapSource c = new FormatConvertedBitmap(b, PixelFormats.Bgra32, null, 0); if (k < 1) c = new FormatConvertedBitmap(new TransformedBitmap(c, new ScaleTransform(k, k)), PixelFormats.Bgra32, null, 0); w = c.PixelWidth; h = c.PixelHeight; dots = new byte[w * h * 4]; c.CopyPixels(dots, w * 4, 0); small = BitmapSource.Create(w, h, 96, 96, PixelFormats.Bgra32, null, dots, w * 4); small.Freeze(); paper.B = small; paper.Line = null; Say(); if (!sh.Asking || card.Parent == null) sh.Show(card, null); Find(-1, -1);
        }
        void Find(int x, int y)
        {
            int my = ++turn; note.Text = S.Get("pic.looking"); take.IsEnabled = false; var d = dots; int a = w, b = h; Action<Tracer.Found> done = delegate(Tracer.Found f) { if (my != turn) return; bool good = f != null && f.Score > (x >= 0 ? 0.05 : 0.16); if (!good && x >= 0 && found != null) { note.Text = S.Get("pic.notthere"); take.IsEnabled = true; return; } found = good ? f : null; paper.Line = good ? f.Line : null; paper.Closed = good && f.Closed; paper.InvalidateVisual(); note.Text = S.Get(good ? "pic.found" : "pic.none"); take.IsEnabled = good; };
            if (Program.Pictures) done(Tracer.Trace(d, a, b, x, y)); else new Thread(delegate() { Tracer.Found f = null; try { f = Tracer.Trace(d, a, b, x, y); } catch { } sh.Dispatcher.BeginInvoke(new Action(delegate { done(f); })); }) { IsBackground = true, Priority = ThreadPriority.BelowNormal }.Start();
        }
        internal Tracer.Found What { get { return found; } }
        // The line as metres, its middle at 0, north up.
        internal static List<double[]> InMetres(List<double[]> line, bool closed, double metres)
        {
            double len = 0, cx = 0, cy = 0; int n = line.Count; for (int i = 0; i < n; i++) { cx += line[i][0] / n; cy += line[i][1] / n; if (i > 0 || closed) { var p = line[(i + n - 1) % n]; len += Math.Sqrt((line[i][0] - p[0]) * (line[i][0] - p[0]) + (line[i][1] - p[1]) * (line[i][1] - p[1])); } } double k = metres / Math.Max(1, len); var o = new List<double[]>(); foreach (var p in line) o.Add(new[] { (p[0] - cx) * k, -(p[1] - cy) * k }); return o;
        }
        void Take()
        {
            if (found == null) return; var line = InMetres(found.Line, found.Closed, Metres); Shape s = null; foreach (double detail in new[] { 0.5, 1.0, 2.0 }) { s = Stroke.Road(line, true, 13.5, detail); if (s != null) break; } if (s == null) { note.Text = S.Get("say.small"); return; } Builder.Hills(s, new Lap(s), Theme.Find(sh.Pref.Get("theme", "toscana")).Rolling, 7); sh.Take(s, title, 7, null);
        }
        // The picture lies under the map: the player draws over it.
        void Over() { double len = Metres; sh.New(); double size = Math.Sqrt(w * (double)w + h * (double)h); sh.Ed.Map.Lay(small, len / (size * 1.6)); }
    }
}
