// The curve of a wheel's or a controller's axis: four or five numbers of its file in GT5\controls and the line they make.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Threading;

namespace Gt5Launcher
{
    class CurveView : FrameworkElement
    {
        public string Kind = "pedal"; public double[] V = { 0, 0, 1, 0, 100 }; double at = double.NaN;
        // Where the pedal or the stick stands now (0..1); NaN: not known.
        public double Now { set { if (value.Equals(at) || Math.Abs(value - at) < 0.002) return; at = value; InvalidateVisual(); } }
        protected override void OnRender(DrawingContext g)
        {
            double w = ActualWidth, h = ActualHeight; if (w < 20 || h < 20) return;
            g.DrawRoundedRectangle(Ui.Card, null, new Rect(0, 0, w, h), 6, 6);
            var thin = new Pen(Ui.Hot, 1); const double m = 14;
            Func<double, double, Point> p = delegate (double x, double y) { return new Point(m + x * (w - 2 * m), h - m - y * (h - 2 * m)); };
            for (int i = 1; i < 4; i++) { g.DrawLine(thin, p(i / 4.0, 0), p(i / 4.0, 1)); g.DrawLine(thin, p(0, i / 4.0), p(1, i / 4.0)); }
            var line = new StreamGeometry();
            using (var c = line.Open())
            {
                c.BeginFigure(p(0, ControlFiles.At(Kind, 0, V)), false, false);
                for (int i = 1; i <= 120; i++) c.LineTo(p(i / 120.0, ControlFiles.At(Kind, i / 120.0, V)), true, true);
            }
            g.DrawGeometry(null, new Pen(Ui.Red, 2.5) { LineJoin = PenLineJoin.Round }, line);
            if (!double.IsNaN(at)) g.DrawEllipse(Ui.Text, null, p(at, ControlFiles.At(Kind, at, V)), 5, 5);
        }
    }

    class Curves
    {
        public class Axis { public string Name, Kind, Label; }          // the name of its line in the file; "steer", "pedal", "stick"
        static readonly string[] Names = { "cu.dead", "cu.end", "cu.lin", "cu.least", "cu.most" };
        readonly Hub A; readonly Side side; readonly List<Axis> axes; readonly Func<ControlFor> device; readonly Func<string, double> live;
        readonly CurveView view = new CurveView { Height = 150, Margin = new Thickness(0, 0, 0, 8) };
        readonly DispatcherTimer rest = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(300) };
        int at; Action write;
        public Curves(Hub a, Side s, List<Axis> l, Func<ControlFor> device, Func<string, double> live)
        {
            A = a; side = s; axes = l; this.device = device; this.live = live;
            rest.Tick += delegate { Flush(); };
        }
        public void Flush() { rest.Stop(); var w = write; write = null; if (w != null) w(); }
        public void Tick() { if (live != null) view.Now = live(axes[at].Name); }

        // Above the rows: which axis, and its line.
        public FrameworkElement Top()
        {
            var p = new StackPanel { Margin = new Thickness(12, 4, 12, 0) };
            var names = new List<string>(); foreach (var x in axes) names.Add(x.Label);
            Value pick;
            if (Segments.Fit(names)) { var sg = new Segments(names.ToArray(), at); sg.Changed += Go; pick = sg; } else { var d = new Drop(names.ToArray(), at, ""); d.Changed += Go; pick = d; }
            p.Children.Add(new Bar(pick));
            var old = view.Parent as Panel; if (old != null) old.Children.Remove(view);
            p.Children.Add(view);
            return p;
        }
        void Go(int i) { Flush(); at = i; side.Again(); }
        double[] AsItIs() { return ControlFiles.CurveAsItIs(axes[at].Name, A.S.Get); }
        static bool Same(double[] a, double[] b, bool pedal) { for (int i = 0; i < 5; i++) if ((!pedal || i != 3) && Math.Abs(a[i] - b[i]) > 0.001) return false; return true; }

        public void Rows()
        {
            var x = axes[at]; var d = device(); string line, key = "curve " + x.Name;
            bool own = ControlFiles.Lines(A.Controls.Text(A.Controls.Used(d))).TryGetValue(key, out line), pedal = x.Kind == "pedal";
            double[] def = AsItIs(), v = own ? ControlFiles.Curve(line) : (double[])def.Clone();
            view.Kind = x.Kind; view.V = v; view.InvalidateVisual();
            for (int i = 0; i < 5; i++)
            {
                if (i == 3 && pedal) continue;                             // a pedal has no least
                int k = i; Row r = null;
                var sl = new Slide(ControlFiles.Least[i], ControlFiles.Most[i], ControlFiles.Step[i], v[i], delegate (double n) { return n.ToString(k == 2 ? "0.0" : "0", CultureInfo.CurrentCulture) + (k == 2 ? "" : " %"); });
                Action changed = delegate
                {
                    r.Changed = Math.Abs(v[k] - def[k]) > 0.001; view.InvalidateVisual();
                    write = delegate { if (!A.Controls.Set(d, key, Same(v, def, pedal) ? "" : ControlFiles.Curve(v, pedal))) A.Say(T.Get("e.oops")); };
                    rest.Stop(); rest.Start();
                };
                sl.Changed += delegate (double n) { v[k] = n; changed(); };
                r = side.Add("curve" + i, T.Get(Names[i]), null, sl);
                r.Changed = Math.Abs(v[i] - def[i]) > 0.001;
                r.Undo = delegate { v[k] = def[k]; sl.Now = def[k]; changed(); };
            }
        }
    }
}
