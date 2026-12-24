// The wheel: which part of which controller steers, brakes and shifts, its buttons and its curves. The controllers are read in a process of their own
// while this is open (WheelReader); WheelWork has the rules.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Threading;

namespace Gt5Launcher
{
    // How far a pedal is down or the wheel is turned.
    class Meter : FrameworkElement
    {
        public bool Middle; float v = float.NaN;
        public Meter() { Width = 150; Height = 6; VerticalAlignment = VerticalAlignment.Center; }
        public float Now { set { if (value.Equals(v)) return; v = value; InvalidateVisual(); } }
        protected override void OnRender(DrawingContext g)
        {
            g.DrawRoundedRectangle(Ui.Off, null, new Rect(0, 0, Width, Height), 3, 3);
            if (float.IsNaN(v)) return;
            double a = Middle ? Width / 2 : 0, b = Middle ? Width / 2 * (1 + Math.Max(-1, Math.Min(1, v))) : Width * Math.Max(0, Math.Min(1, v));
            if (Math.Abs(a - b) > 0.5) g.DrawRoundedRectangle(Ui.Red, null, new Rect(Math.Min(a, b), 0, Math.Abs(a - b), Height), 3, 3);
            if (Middle) g.DrawRectangle(Ui.Text, null, new Rect(Width / 2 - 1, -3, 2, Height + 6));
        }
    }
    // That, or a word, beside the button that sets it.
    class Gauge : Value
    {
        public readonly Meter M = new Meter(); public readonly Catch C; readonly TextBlock word;
        public Gauge(Catch c)
        {
            C = c; word = Ui.Label("", 14, Ui.Dim); word.TextAlignment = TextAlignment.Right; word.VerticalAlignment = VerticalAlignment.Center;
            var g = new Grid { Width = 150, Margin = new Thickness(0, 0, 18, 0) }; g.Children.Add(M); g.Children.Add(word);
            var p = new StackPanel { Orientation = Orientation.Horizontal }; p.Children.Add(g); p.Children.Add(c); Child = p;
        }
        public string Word { set { if (word.Text != value) word.Text = value; M.Visibility = value == null || value == "" ? Visibility.Visible : Visibility.Hidden; } }
        public override bool On(NavKey k) { return C.On(k); }
        public override string Says { get { return C.Says; } }
    }

    class WheelPart
    {
        public static List<DiDevice> Made;                 // pictures and tests: these controllers instead of the PC's
        static readonly string[] Main = { "steer", "throttle", "brake", "clutch", "shifter" },
            Buttons1 = { "cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2" }, Dpad = { "up", "down", "left", "right", "select", "start", "l3", "r3" },
            Dfgt = { "plus", "minus", "dialcw", "dialccw", "enter", "ps" };
        readonly Hub A; readonly Shell s; readonly Side side; readonly WheelWork w; readonly WheelReader reader; readonly Curves curves; readonly Btn export, reset;
        readonly DispatcherTimer tick = new DispatcherTimer(DispatcherPriority.Input) { Interval = TimeSpan.FromMilliseconds(30) };
        readonly Dictionary<string, Catch> boxes = new Dictionary<string, Catch>();
        readonly Dictionary<string, Gauge> gauges = new Dictionary<string, Gauge>();
        readonly Dictionary<string, Row> rows = new Dictionary<string, Row>();
        int listSeen; bool ended, testing;

        public static WheelPart Open(Hub A) { return new WheelPart(A); }
        public WheelWork Work { get { return w; } }
        public Side Side { get { return side; } }
        WheelPart(Hub a)
        {
            A = a; s = a.Shell;
            w = new WheelWork(A.S.Get, delegate (string k, string v) { if (A.S.Get(k) == v) return; A.S.Set(k, v); A.Save(); }, A.Controls);
            w.Say = delegate (string line) { s.Say(line); };
            side = new Side(196, new Thickness(-14, 0, 28, 0), new Thickness(0, -4, 0, 0));
            side.Part("main", T.Get("wh.main")); side.Part("buttons", T.Get("kp.buttons")); side.Part("dpad", T.Get("wh.dpad")); side.Part("more", T.Get("wh.more")); side.Part("curves", T.Get("wh.curves"));
            var ax = new List<Curves.Axis>();
            foreach (string x in new[] { "steer", "throttle", "brake", "clutch" }) ax.Add(new Curves.Axis { Name = x, Kind = x == "steer" ? "steer" : "pedal", Label = T.Get("wh." + x) });
            curves = new Curves(A, side, ax, Device, Live);
            side.Top = delegate (string id) { return id == "curves" ? curves.Top() : null; };
            side.Fill = Fill;
            ControlShare.At(side, Import, Export, Reset, out export, out reset);
            if (Made != null) w.List(Made);
            else if (!A.Look) { reader = new WheelReader(delegate (string line) { ProblemReport.Log(A.P, line); }); reader.Start(); }
            w.Changed = Changed;
            var box = new Grid(); box.Children.Add(side);
            s.Sheet2(T.Get("wh.title"), box, 1000, 620, Close);
            side.Open("main"); s.Put(side.Tab, s.ByKeys);
            tick.Tick += delegate { Tick(); };
            if (Made != null) Live(); else tick.Start();
        }
        void Close()
        {
            tick.Stop(); curves.Flush(); s.Taker = null; w.Changed = delegate { };
            if (reader != null) ThreadPool.QueueUserWorkItem(delegate { reader.Stop(); });
            s.RefreshAll();
        }
        ControlFor Device() { return w.Wheel != null ? w.Device() : A.Devices.For(true) ?? ControlFor.All(true); }
        double Live(string axis)
        {
            if (axis == "steer") { float t = w.SteerNow(); return float.IsNaN(t) ? double.NaN : Math.Min(1, Math.Abs(t)); }
            var r = w.Reads[Array.IndexOf(WheelSetup.PedalWord, axis)];
            return r.Dev == null || !r.Dev.Ok || r.Axis < 0 ? double.NaN : WheelMath.Pedal(r, 0);
        }

        void Fill(string part)
        {
            curves.Flush(); if (w.Waiting != "") { w.Stop(); s.Taker = null; }
            boxes.Clear(); gauges.Clear(); rows.Clear();
            if (part == "curves") { curves.Rows(); return; }
            if (part == "main")
            {
                foreach (string x in Main) Part1(x);
                if (w.Wheel == null || w.Wheel.FF) side.Add("test", T.Get("wh.force"), null, new Buttons(new Btn(T.Get("wh.test"), Look2.Plain, Test) { Width = 170 }) { Margin = new Thickness(0, 0, 34, 0) });
            }
            else foreach (string b in part == "buttons" ? Buttons1 : part == "dpad" ? Dpad : A.S.Get("PS3_WHEEL_MODEL") == "dfgt" ? Join(Dfgt, "songnext", "songprev") : new[] { "songnext", "songprev" }) Button(b);
            if (part == "more")
            {
                string v; bool on = ControlFiles.Lines(A.Controls.Text(A.Controls.Used(Device()))).TryGetValue("watch", out v) && v.ToLowerInvariant() == "reopen";
                var sw = new OnOff(on, T.Get("on"), T.Get("off")); Row r = null;
                sw.S.Changed += delegate (bool now) { if (!A.Controls.Set(Device(), "watch", now ? "reopen" : "")) A.Say(T.Get("e.oops")); r.Changed = now; };
                r = side.Add("watch", T.Get("wh.watch"), null, sw); r.Changed = on;
                r.Undo = delegate { A.Controls.Set(Device(), "watch", ""); side.Again(); };
            }
            Show();
        }
        static string[] Join(string[] a, params string[] b) { var l = new List<string>(a); l.AddRange(b); return l.ToArray(); }

        // Steering, a pedal, the shifter: how it stands now and the button that sets it.
        void Part1(string x)
        {
            int p = Array.IndexOf(WheelSetup.PedalWord, x);
            var c = new Catch(null, 170, delegate { Set(x); }); var g = new Gauge(c); g.M.Middle = x == "steer";
            Value v = g;
            if (p >= 0) v = new WithMenu(g, delegate
            {
                var l = new List<Entry>();
                if (w.CanReverse(p)) l.Add(new Entry(T.Get("wh.reverse"), delegate { w.Reverse(p); }));
                if (w.Setup.PedalAxis[p] != "none") l.Add(new Entry(T.Get("none"), delegate { w.None(x); }));
                return l;
            });
            else g.Margin = new Thickness(0, 0, 34, 0);
            bool there; string from = w.From(x, out there);
            var r = side.Add(x, T.Get("wh." + x), from, v); r.Undo = delegate { s.Taker = null; w.Back(x); };
            boxes[x] = c; gauges[x] = g; rows[x] = r;
        }
        void Button(string b)
        {
            var c = new Catch(null, 220, delegate { Set("button " + b); });
            var r = side.Add(b, T.Get(b == "circle" ? "wh.circle" : b == "songnext" ? "pk.next" : b == "songprev" ? "pk.prev" : "kb.b." + b), null,
                new WithMenu(c, delegate { var l = new List<Entry>(); if (w.Word(b) != "" || Hat(b)) l.Add(new Entry(T.Get("none"), delegate { w.None(b); })); return l; }));
            r.Undo = delegate { s.Taker = null; w.Back(b); };
            boxes[b] = c; rows[b] = r;
        }
        // The d-pad comes from the wheel's own unless buttons were named for it.
        bool Hat(string b) { return Array.IndexOf(Dpad, b) < 4 && Array.IndexOf(Dpad, b) >= 0 && !w.Touched(b); }

        void Set(string part)
        {
            if (w.Waiting == part) { s.Taker = null; w.Stop(); return; }
            if (A.Game.Up) { s.Say(T.Get("fail.game")); return; }
            if (reader != null && reader.Failed) { s.Say(T.Get("wh.failed")); return; }
            w.Begin(part);
            s.Taker = delegate (string k) { if (k == "Esc") { s.Taker = null; w.Stop(); } };
        }
        void Changed()
        {
            if (w.Waiting == "") s.Taker = null;
            // Another controller's name under a part: the row is another one.
            foreach (string x in Main) if (rows.ContainsKey(x)) { bool there; string from = w.From(x, out there), was = rows[x].Under == null ? "" : rows[x].Under.Text; if (from != was) { side.Again(); return; } }
            Show();
        }
        void Show()
        {
            foreach (var kv in boxes)
            {
                string x = kv.Key; bool main = gauges.ContainsKey(x), wait = w.Waiting == (main ? x : "button " + x);
                string n = main ? "" : w.Word(x);
                kv.Value.Show(!wait ? main ? T.Get("wh.set") : Hat(x) ? T.Get("wh.dpad") : n == "" ? T.Get("none") : n[0] == 's' ? string.Format(T.Get("wh.shbtn"), n.Substring(1)) : string.Format(T.Get("wh.btn"), n)
                    : !main ? T.Get("wh.press") : x == "steer" ? T.Get("wh.turn") : x == "shifter" ? (w.Gear < 6 ? string.Format(T.Get("wh.gear"), w.Gear + 1) : T.Get("wh.gearr")) : T.Get("wh.push"), wait);
                rows[x].Changed = w.Touched(x);
            }
            bool any = A.Controls.Used(Device()) != ""; foreach (string k in WheelWork.Switches) if (A.S.Get(k) != "") any = true;
            reset.Visibility = any ? Visibility.Visible : Visibility.Collapsed; export.Visibility = w.Wheel != null ? Visibility.Visible : Visibility.Collapsed;
            Live();
        }
        void Live()
        {
            foreach (var kv in gauges)
            {
                int p = Array.IndexOf(WheelSetup.PedalWord, kv.Key); bool there; w.From(kv.Key, out there); string word = "";
                bool known = w.Devs.Count > 0;
                if (p >= 0 && (w.Setup.PedalAxis[p] == "none" || (known && there && w.Reads[p].Axis < 0))) word = T.Get("none");
                else if (known && !there) word = T.Get("wh.away");
                else if (kv.Key == "shifter") { string g = w.GearIn(); word = g == "" ? " " : g; }
                kv.Value.Word = word;
                kv.Value.M.Now = p >= 0 ? w.PedalNow(p) : kv.Key == "steer" ? w.SteerNow() : float.NaN;
            }
            foreach (var kv in boxes) if (!gauges.ContainsKey(kv.Key)) kv.Value.Lit = w.Down(kv.Key);
            if (side.At == "curves") curves.Tick();
        }
        void Tick()
        {
            if (reader == null) return;
            if (reader.ListNo != listSeen) { listSeen = reader.ListNo; w.List(reader.Devices()); if (side.At == "main" || side.At == "curves") side.Again(); if (w.Devs.Count == 0) s.Say(T.Get("wh.nobody")); }
            w.Tick(reader.Read);
            if (reader.Failed && !ended) { ended = true; s.Taker = null; w.Stop(); s.Say(T.Get("wh.failed")); }
            Live();
        }

        // A gentle push both ways: 15 % of the wheel's full force at most (a direct-drive wheel's full force is a lot), less where less is set.
        void Test()
        {
            if (testing || w.Wheel == null || reader == null) return;
            if (A.Game.Up) { s.Say(T.Get("fail.game")); return; }
            int set, pct = 15;
            if (int.TryParse(A.Controls.Says("PS3_WHEEL_FFB") ?? A.S.Get("PS3_WHEEL_FFB"), NumberStyles.Integer, CultureInfo.InvariantCulture, out set))
            { if (set <= 0) { s.Say(T.Get("wh.zero")); return; } pct = Math.Max(3, Math.Min(15, set * 15 / 100)); }
            var d = w.Wheel; testing = true;
            ThreadPool.QueueUserWorkItem(delegate
            {
                string r = reader.Push(d, pct);
                A.Later(delegate { testing = false; if (r != "") s.Say(T.Get(r == "busy" ? "wh.busy" : r == "stopped" ? "wh.failed" : "wh.noforce")); });
            });
        }

        void Import()
        {
            ControlShare.Import(A, delegate (ControlFor d) { if (!d.Wheel) return false; foreach (string k in WheelWork.Switches) if (A.S.Get(k) != "" && !k.EndsWith("_DEVICE")) return true; return false; },
                delegate (ControlFor d) { if (d.Wheel && (w.Wheel == null || A.Controls.Used(w.Device()) == A.Controls.Own(d))) w.Yield(ControlFiles.Lines(A.Controls.Text(A.Controls.Own(d)))); side.Open(side.At); });
        }
        void Export() { curves.Flush(); if (w.Wheel != null) ControlShare.Export(A, w.Wheel.Name, w.Export()); }
        void Reset()
        {
            curves.Flush();
            s.Ask(T.Get("wh.title"), T.Get("wh.resetask"), T.Get("b.reset"), T.Get("b.cancel"), delegate { s.Taker = null; w.Reset(); side.Open(side.At); s.Put(side.Tab, s.ByKeys); }, null);
        }
    }
}
