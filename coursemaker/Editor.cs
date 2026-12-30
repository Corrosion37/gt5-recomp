// GT5 Course Maker: the page a track is made on: the map and the 3D view side by side, the tools on the left, the hills below.
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5CourseMaker
{
    // A tool on the left: a drawing over a word.
    class RailBtn : Border, ITap
    {
        public void Tap() { if (Click != null) Click(); }
        bool on; readonly TextBlock text; readonly UIElement icon; public event Action Click;
        public RailBtn(string iconName, string word)
        {
            Width = 72; Height = 62; CornerRadius = new CornerRadius(10); Cursor = Cursors.Hand; Focusable = true; FocusVisualStyle = null; Margin = new Thickness(6, 3, 6, 3); BorderThickness = new Thickness(1.5); var p = new StackPanel { VerticalAlignment = VerticalAlignment.Center };
            icon = Ui.Icon(iconName, Ui.Text, 25); ((FrameworkElement)icon).HorizontalAlignment = HorizontalAlignment.Center; p.Children.Add(icon); text = Ui.Bold(word, 11.5, Ui.Text); text.HorizontalAlignment = HorizontalAlignment.Center; text.Margin = new Thickness(2, 4, 2, 0); p.Children.Add(text); Child = p; System.Windows.Automation.AutomationProperties.SetName(this, word);
            MouseEnter += delegate { Show(); }; MouseLeave += delegate { Show(); }; GotKeyboardFocus += delegate { Show(); }; LostKeyboardFocus += delegate { Show(); }; MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e) { e.Handled = true; if (Click != null) Click(); }; KeyDown += delegate(object s, KeyEventArgs e) { if (e.Key == Key.Enter || e.Key == Key.Space) { e.Handled = true; if (Click != null) Click(); } }; Show();
        }
        public bool On { get { return on; } set { on = value; Show(); } }
        void Show() { Background = on ? Ui.Red : IsMouseOver ? Ui.Hot : Ui.Clear; BorderBrush = IsKeyboardFocused && Btn.Keys ? Ui.White : Ui.Clear; text.Foreground = on ? Ui.White : Ui.Text; }
        protected override System.Windows.Automation.Peers.AutomationPeer OnCreateAutomationPeer() { return new System.Windows.Automation.Peers.FrameworkElementAutomationPeer(this); }
    }

    // One piece on the palette, drawn like the road on the map.
    class PieceTile : FrameworkElement, ITap
    {
        public void Tap() { if (Click != null) Click(); }
        public readonly Piece P; bool on; readonly Geometry road; public event Action Click;
        public PieceTile(Piece p) { P = p; Width = 84; Height = 74; Cursor = Cursors.Hand; Focusable = true; FocusVisualStyle = null; GotKeyboardFocus += delegate { InvalidateVisual(); }; LostKeyboardFocus += delegate { InvalidateVisual(); }; KeyDown += delegate(object s, KeyEventArgs e) { if (e.Key == Key.Enter || e.Key == Key.Space) { e.Handled = true; Tap(); } }; road = Geometry.Parse(p.Look); road.Freeze(); Margin = new Thickness(1); System.Windows.Automation.AutomationProperties.SetName(this, p.Name); }
        public bool On { get { return on; } set { on = value; InvalidateVisual(); } }
        protected override void OnMouseEnter(MouseEventArgs e) { InvalidateVisual(); }
        protected override void OnMouseLeave(MouseEventArgs e) { InvalidateVisual(); }
        protected override void OnMouseLeftButtonDown(MouseButtonEventArgs e) { e.Handled = true; if (Click != null) Click(); }
        protected override void OnRender(DrawingContext g)
        {
            double w = ActualWidth, h = ActualHeight; g.DrawRoundedRectangle(on ? Ui.Red : IsMouseOver ? Ui.Hot : Ui.Clear, null, new Rect(0, 0, w, h), 8, 8); if (IsKeyboardFocused && Btn.Keys) g.DrawRoundedRectangle(null, new Pen(Ui.White, 1.5), new Rect(0.75, 0.75, w - 1.5, h - 1.5), 8, 8); g.DrawRoundedRectangle(Ui.Paper, null, new Rect(5, 5, w - 10, 45), 5, 5);
            g.PushTransform(new TranslateTransform(w / 2 - 29, 5 + 22.5 - 17.4)); g.PushTransform(new ScaleTransform(0.58, 0.58)); g.DrawGeometry(null, Ui.Line2(Ui.CInk, 11), road); g.DrawGeometry(null, new Pen(Ui.Paper, 1.8) { DashStyle = new DashStyle(new[] { 4.0, 3.4 }, 0) }, road); g.Pop(); g.Pop();
            var t = Ui.Write(P.Name, 11.5, Ui.White, false); t.MaxTextWidth = w - 4; t.MaxLineCount = 1; t.Trimming = TextTrimming.CharacterEllipsis; t.TextAlignment = TextAlignment.Center; g.DrawText(t, new Point(2, 53));
        }
    }

    class Editor : Grid
    {
        public readonly Shell Sh; public readonly Doc D; public readonly MapView Map; public readonly Stage View; public readonly Strip Hills; readonly MapView mini;
        readonly RailBtn[] rail; readonly Border card = new Border { Background = Ui.Slate, CornerRadius = new CornerRadius(10), Padding = new Thickness(14, 7, 14, 7) }; readonly WrapPanel bar = new WrapPanel(); readonly Grid views = new Grid(), mapSide = new Grid(), viewSide = new Grid(); readonly GridSplitter seam;
        readonly TextBox name; readonly TextBlock facts; readonly Btn undo, redo, place, ride, pause, live, save; readonly Pick show, sky; readonly Slide hour; readonly TextBlock hourText, speed, lapTime; readonly Border hud; readonly Btn whole; bool setting; int shown = 1; readonly List<PieceTile> tiles = new List<PieceTile>(); Slide sTight, sLean, sLong, sWide, sHills; TextBlock cardTitle, sLongText, sWideText, sHillsText; Border liveDot; TextBlock liveText; Border livePill;

        int loads, namedIn = -1;                                      // which track the name box was opened for: what is typed there never goes to another one
        public void Named() { if (namedIn != loads) return; string v = name.Text.Trim(); if (v != D.P.Title) D.Set(delegate(TrackProject p) { p.Title = v; }, null); }
        public Editor(Shell sh)
        {
            Sh = sh; D = sh.D; Background = Ui.Bg; RowDefinitions.Add(new RowDefinition { Height = new GridLength(58) }); RowDefinitions.Add(new RowDefinition()); RowDefinitions.Add(new RowDefinition { Height = new GridLength(112) }); ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(84) }); ColumnDefinitions.Add(new ColumnDefinition());
            Map = new MapView(D); View = new Stage(D, Map); Hills = new Strip(D); mini = new MapView(D) { Mini = true, IsHitTestVisible = false, Width = 190, Height = 150 };

            // ---- the top ----
            var top = new DockPanel { LastChildFill = true, Margin = new Thickness(10, 0, 12, 0) }; SetColumnSpan(top, 2); Children.Add(top); topBar = top;
            var back = new Btn("back", null, Kind.Bare) { Tip = S.Get("ed.back") }; back.Click += delegate { Sh.Home(); }; DockPanel.SetDock(back, Dock.Left); top.Children.Add(back);
            var right = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center }; DockPanel.SetDock(right, Dock.Right); top.Children.Add(right); topRight = right;
            undo = Ui.Put(right, new Btn("undo", null, Kind.Bare) { Tip = S.Get("ed.undo") }); redo = Ui.Put(right, new Btn("redo", null, Kind.Bare) { Tip = S.Get("ed.redo") }); undo.Click += D.Undo; redo.Click += D.Redo;
            show = new Pick(new[] { "map", "both", "cube" }, new[] { S.Get("ed.map"), S.Get("ed.both"), S.Get("ed.3d") }, Kind.Quiet) { Margin = new Thickness(12, 0, 12, 0) }; right.Children.Add(show); show.Chosen += Show;
            var more = Ui.Put(right, new Btn("more", null, Kind.Bare) { Tip = S.Get("ed.more"), Margin = new Thickness(0, 0, 8, 0) }); more.Click += delegate { Sh.More(more); };
            save = Ui.Put(right, new Btn("save", S.Get("ed.save"), Kind.White) { Margin = new Thickness(0, 0, 8, 0) }); save.Click += delegate { Sh.SaveToGame(); };
            live = Ui.Put(right, new Btn("game", S.Get("ed.live"), Kind.Red)); live.Click += delegate { Sh.Live.Press(); };
            var left = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(6, 0, 10, 0) }; top.Children.Add(left);
            name = new TextBox { FontFamily = Ui.Head, FontWeight = FontWeights.Bold, FontStretch = FontStretches.Condensed, FontSize = 25, Foreground = Ui.White, Background = Ui.Clear, BorderThickness = new Thickness(0, 0, 0, 1.5), BorderBrush = Ui.Clear, CaretBrush = Ui.White, SelectionBrush = Ui.Red, MaxLength = 40, MinWidth = 60, MaxWidth = 340, Padding = new Thickness(2, 0, 2, 0), VerticalAlignment = VerticalAlignment.Center, FocusVisualStyle = null }; System.Windows.Automation.AutomationProperties.SetName(name, S.Get("ed.name")); left.Children.Add(name);
            D.Loaded += delegate { loads++; }; name.GotKeyboardFocus += delegate { namedIn = loads; name.BorderBrush = Ui.Red; if (D.P.Title == "") { name.Text = ""; } else name.SelectAll(); }; name.LostKeyboardFocus += delegate { name.BorderBrush = Ui.Clear; Named(); namedIn = -1; Head(); }; name.KeyDown += delegate(object s, KeyEventArgs e) { if (e.Key == Key.Enter || e.Key == Key.Escape) { e.Handled = true; if (e.Key == Key.Escape) name.Text = D.P.Title; Map.Focus(); } };
            facts = Ui.Label("", 13, Ui.Dim); facts.Margin = new Thickness(12, 4, 0, 0); left.Children.Add(facts); top.SizeChanged += delegate { Facts(); }; right.SizeChanged += delegate { Facts(); }; name.SizeChanged += delegate { Facts(); };

            // ---- the tools ----
            var tools = new StackPanel { Margin = new Thickness(0, 4, 0, 0) }; SetRow(tools, 1); SetRowSpan(tools, 2); Children.Add(tools); string[] t = { "draw", "shape", "width", "hills", "pieces" }; rail = new RailBtn[5];
            for (int i = 0; i < 5; i++) { int n = i; rail[i] = Ui.Put(tools, new RailBtn(t[i], S.Get("tool." + t[i]))); rail[i].ToolTip = S.Get("tool." + t[i] + ".tip") + "  (" + (i + 1) + ")"; rail[i].Click += delegate { Use((Tool)n); }; }

            // ---- the map and the 3D view ----
            SetRow(views, 1); SetColumn(views, 1); Children.Add(views); views.ColumnDefinitions.Add(new ColumnDefinition()); views.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); views.ColumnDefinitions.Add(new ColumnDefinition());
            mapSide.Children.Add(Map); card.Child = bar; Ui.At(card, HorizontalAlignment.Left, VerticalAlignment.Top, 12, 12, 0, 0); mapSide.Children.Add(card); views.Children.Add(mapSide); seam = new GridSplitter { Width = 6, Background = Ui.Bg, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Stretch, ResizeBehavior = GridResizeBehavior.PreviousAndNext, Focusable = false }; SetColumn(seam, 1); views.Children.Add(seam);
            var fit = new Btn("fit", null, Kind.White) { Tip = S.Get("ed.fit") }; Ui.At(fit, HorizontalAlignment.Right, VerticalAlignment.Bottom, 0, 0, 12, 12); fit.Click += Map.Fit; mapSide.Children.Add(fit);
            SetColumn(viewSide, 2); views.Children.Add(viewSide); viewSide.Children.Add(View);
            place = new Btn("place", "", Kind.Glass); Ui.At(place, HorizontalAlignment.Left, VerticalAlignment.Top, 12, 12, 0, 0); place.Click += delegate { Sh.Places(); }; viewSide.Children.Add(place);
            var air = new Border { Background = Ui.Glass, CornerRadius = new CornerRadius(8), Padding = new Thickness(4, 0, 12, 0), Height = 38 }; Ui.At(air, HorizontalAlignment.Right, VerticalAlignment.Top, 0, 12, 12, 0); var airIn = new StackPanel { Orientation = Orientation.Horizontal }; air.Child = airIn; viewSide.Children.Add(air);
            sky = new Pick(new[] { "sun", "rain", "snow" }, new[] { S.Get("wx.1"), S.Get("wx.2"), S.Get("wx.3") }, Kind.Glass) { Background = Ui.Clear }; airIn.Children.Add(sky); sky.Chosen += delegate(int i) { D.Set(delegate(TrackProject p) { p.Weather = i + 1; }, null); };
            hour = new Slide(S.Get("ed.hour")) { Width = 116, Margin = new Thickness(8, 0, 8, 0), VerticalAlignment = VerticalAlignment.Center }; airIn.Children.Add(hour); hourText = Ui.Bold("", 13, Ui.White); hourText.Width = 38; airIn.Children.Add(hourText); hour.Moved += delegate(double v) { D.Set(delegate(TrackProject p) { var at = Theme.Usable(p.Theme); p.StartMinutes = at.Within((int)Math.Round((at.First + v * at.Hours) * 12) * 5); }, "hour"); };
            ride = new Btn("wheel", S.Get("ed.ride"), Kind.Red); Ui.At(ride, HorizontalAlignment.Left, VerticalAlignment.Bottom, 12, 0, 0, 12); ride.Click += delegate { View.Ride(); }; viewSide.Children.Add(ride);
            whole = new Btn("fit", null, Kind.Glass) { Tip = S.Get("ed.fit") }; Ui.At(whole, HorizontalAlignment.Right, VerticalAlignment.Bottom, 0, 0, 12, 12); whole.Click += delegate { View.Whole(false); }; viewSide.Children.Add(whole);
            var miniBox = new Border { Child = mini, Opacity = 0.94, IsHitTestVisible = false, Clip = new RectangleGeometry(new Rect(0, 0, 190, 150), 10, 10) }; Ui.At(miniBox, HorizontalAlignment.Right, VerticalAlignment.Bottom, 0, 0, 12, 60); viewSide.Children.Add(miniBox); miniBox.Visibility = Visibility.Collapsed; miniHost = miniBox;
            // the ride: how fast, how long
            hud = new Border { Background = Ui.Glass, CornerRadius = new CornerRadius(12), Padding = new Thickness(20, 6, 10, 8), Visibility = Visibility.Collapsed }; Ui.At(hud, HorizontalAlignment.Center, VerticalAlignment.Bottom, 0, 0, 0, 14); var hi = new StackPanel { Orientation = Orientation.Horizontal }; hud.Child = hi; viewSide.Children.Add(hud);
            speed = Ui.Title("0", 46, Ui.White); speed.Width = 76; speed.TextAlignment = TextAlignment.Right; hi.Children.Add(speed); var kmh = Ui.Bold(S.Get("unit.kmh"), 13, Ui.Dim); kmh.Margin = new Thickness(6, 12, 22, 0); hi.Children.Add(kmh); lapTime = Ui.Title("0:00.0", 26, Ui.White); lapTime.Width = 84; hi.Children.Add(lapTime); pause = Ui.Put(hi, new Btn("pause", null, Kind.Bare) { Tip = S.Get("ed.pause") }); pause.Click += delegate { View.Paused = !View.Paused; Rode(); }; var stop = Ui.Put(hi, new Btn("close", null, Kind.Bare) { Tip = S.Get("ed.stop") }); stop.Click += View.StopRide;
            // the running game
            livePill = new Border { Background = Ui.Glass, CornerRadius = new CornerRadius(15), Height = 30, Padding = new Thickness(12, 0, 14, 0), Visibility = Visibility.Collapsed }; Ui.At(livePill, HorizontalAlignment.Center, VerticalAlignment.Top, 0, 60, 0, 0); var lp = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center }; livePill.Child = lp; liveDot = new Border { Width = 9, Height = 9, CornerRadius = new CornerRadius(5), Background = Ui.Red, Margin = new Thickness(0, 0, 8, 0), VerticalAlignment = VerticalAlignment.Center }; lp.Children.Add(liveDot); liveText = Ui.Bold("", 13, Ui.White); lp.Children.Add(liveText); viewSide.Children.Add(livePill);

            SetRow(Hills, 2); SetColumn(Hills, 1); Hills.Margin = new Thickness(0, 6, 0, 0); Children.Add(Hills);

            Map.Along += Along; Map.Picked += Cards; Map.Moved += delegate { Hills.Over = Map.Over; Hills.InvalidateVisual(); View.Again(); }; Hills.Moved += delegate { Map.Over = Hills.Over; Map.InvalidateVisual(); View.Again(); }; View.Moved += delegate(double s) { Map.Over = s; Hills.Over = s; Map.InvalidateVisual(); Hills.InvalidateVisual(); };
            Map.Say += Sh.Say; View.Rode += Rode; Map.Used += delegate { if (Map.Tool == Tool.Draw && D.Has) Use(Tool.Shape); }; D.Changed += delegate(bool drag) { Head(); Cards2(); if (!drag) Left(); }; D.Loaded += delegate { Use(D.Has ? Tool.Shape : Tool.Draw); Head(); Dispatcher.BeginInvoke(new Action(Left)); }; show.At = 1; Use(Tool.Draw); Show(1);
        }
        readonly Border miniHost;

        // ---- what is shown ---------------------------------------------------------------------------------------------------
        public void Show(int which) { shown = which; if (IsVisible) Sh.Pref.Set("view", which.ToString()); Lay(); }
        // A new track is one large sheet of paper; the rest comes with the road.
        void Lay()
        {
            int which = D.Has ? shown : 0; bool had = Hills.Visibility == Visibility.Visible; Hills.Visibility = D.Has ? Visibility.Visible : Visibility.Collapsed; RowDefinitions[2].Height = new GridLength(D.Has ? 112 : 0); show.At = shown; show.IsEnabled = D.Has; if (had != D.Has) { UpdateLayout(); Map.Fit(); } mapSide.Visibility = which == 2 ? Visibility.Collapsed : Visibility.Visible; viewSide.Visibility = which == 0 ? Visibility.Collapsed : Visibility.Visible; seam.Visibility = which == 1 ? Visibility.Visible : Visibility.Collapsed;
            views.ColumnDefinitions[0].Width = which == 2 ? new GridLength(0) : new GridLength(1, GridUnitType.Star); views.ColumnDefinitions[2].Width = which == 0 ? new GridLength(0) : new GridLength(1, GridUnitType.Star); miniHost.Visibility = which == 2 ? Visibility.Visible : Visibility.Collapsed;
            // the tool's card goes where the work is
            var host = which == 2 ? viewSide : mapSide; if (card.Parent != host) { ((Grid)card.Parent).Children.Remove(card); host.Children.Add(card); } card.Margin = which == 2 ? new Thickness(12, 60, 12, 0) : new Thickness(12, 12, 12, 0); Again();
        }
        public int Shown { get { return shown; } }
        void Again() { View.Again(); }
        public void Carry(Piece p) { Map.Carried = p; foreach (var o in tiles) o.On = o.P == p; }
        public void Use(Tool t) { if (t == Tool.Piece && Map.Carried == null) Map.Carried = Piece.All[0]; Map.Tool = t; if (spot >= 0) { spot = -1; Map.DemoPiece(-1); Hills.Over = View.Over = -1; Hills.InvalidateVisual(); } for (int i = 0; i < 5; i++) rail[i].On = i == (int)t; for (int i = 1; i < 5; i++) { rail[i].IsEnabled = D.Has; rail[i].Opacity = D.Has ? 1 : 0.35; } if (t != Tool.Draw && View.Riding) View.StopRide(); Cards(); View.Again(); }
        static string Clock(double t) { int m = (int)(t / 60); return m + ":" + (t - m * 60).ToString("00.0", System.Globalization.CultureInfo.InvariantCulture); }
        void Rode()
        {
            bool r = View.Riding; hud.Visibility = r ? Visibility.Visible : Visibility.Collapsed; ride.Visibility = whole.Visibility = place.Visibility = r ? Visibility.Collapsed : Visibility.Visible; card.Visibility = r && shown == 2 ? Visibility.Collapsed : Visibility.Visible; if (r) { speed.Text = Math.Round(View.RideV * 3.6).ToString("0"); lapTime.Text = Clock(View.RideTime); if (pause.Tag as string != (View.Paused ? "1" : "0")) { pause.Tag = View.Paused ? "1" : "0"; pause.Icon(View.Paused ? "play" : "pause"); } }
            double s = r && View.Pace != null ? View.RideS / View.Pace.Length * (D.L == null ? 1 : D.L.Length) : -1; Map.Ride = s; mini.Ride = r ? s : -1; Hills.Ride = s; Map.InvalidateVisual(); mini.InvalidateVisual(); Hills.InvalidateVisual();
        }
        public void Game(string what, bool good) { livePill.Visibility = what == null ? Visibility.Collapsed : Visibility.Visible; if (what != null) { liveText.Text = what; liveDot.Background = good ? Ui.Fix(Ui.Rgb(0x5FB05A)) : Ui.Knob; } GameSays = what; }
        public string GameSays;
        public void LiveText(string s) { live.Text = s; }
        public void CarAt(double[] xy, double[] xyz) { Map.Car = xy; mini.Car = xy; View.Car = xyz; Map.InvalidateVisual(); mini.InvalidateVisual(); View.Again(); }

        // As many of the facts as there is room for.
        void Facts()
        {
            if (!D.Has) { facts.Text = ""; return; } string[] f = { Ui.Km(D.R.Length), string.Format(S.Get(D.Corners() == 1 ? "ed.corner1" : "ed.corners"), D.Corners()), string.Format(S.Get("ed.up"), Math.Round(D.Highest())) }; double room = topBar.ActualWidth < 1 ? 9999 : topBar.ActualWidth - topRight.ActualWidth - 38 - Math.Max(60, name.ActualWidth) - 44;
            string s = ""; for (int i = 0; i < 3; i++) { string t = (s == "" ? "" : s + "   ") + f[i]; if (Ui.Write(t, 13, Ui.Dim, false).WidthIncludingTrailingWhitespace > room) break; s = t; } facts.Text = s;
        }
        readonly DockPanel topBar; readonly StackPanel topRight;
        bool laid;
        void Left() { if (D.Laid) { D.Laid = false; Sh.Say("undo:" + S.Get("ed.laid")); } var t = D.Left; if (t == null) return; D.Left = null; Sh.Say(string.Format(S.Get("ed.moved"), D.T.Name, t.Name)); }
        int Hour { get { return D.T.Within(D.P.StartMinutes); } }      // a place has its own hours: another one is moved into them, as the game does
        void Head()
        {
            if (laid != D.Has) { laid = D.Has; Lay(); }
            setting = true; undo.IsEnabled = D.CanUndo; redo.IsEnabled = D.CanRedo; if (!name.IsKeyboardFocused) name.Text = D.Name; Facts();
            place.Text = D.T.Name; sky.Allow(2, D.T.Snow > 0); sky.At = Math.Max(0, D.P.Weather - 1); hour.Visibility = hourText.Visibility = D.T.Hours > 0 ? Visibility.Visible : Visibility.Collapsed; if (!hour.Held && D.T.Hours > 0) hour.Value = (Hour / 60.0 - D.T.First) / D.T.Hours; hourText.Text = (Hour / 60) + ":" + (Hour % 60).ToString("00"); live.IsEnabled = save.IsEnabled = D.Has; ride.IsEnabled = D.Has; whole.Visibility = D.Has && !View.Riding ? Visibility.Visible : Visibility.Collapsed; setting = false;
        }

        // ---- the card of the tool in hand ------------------------------------------------------------------------------------
        Slide Row(string word, string lo, string hi, out TextBlock value)
        {
            var box = new StackPanel { Width = 150, Margin = new Thickness(bar.Children.Count > 0 ? 16 : 0, 0, 0, 0), VerticalAlignment = VerticalAlignment.Center }; var head = new DockPanel(); value = Ui.Bold(hi ?? "", 12.5, lo != null ? Ui.Text : Ui.White); DockPanel.SetDock(value, Dock.Right); head.Children.Add(value); head.Children.Add(Ui.Bold(lo ?? word, 12.5, Ui.Text)); box.Children.Add(head); var s = new Slide(word) { Height = 24 }; box.Children.Add(s); bar.Children.Add(box); return s;
        }
        void Hold(Slide s, Action<double> f) { s.Moved += delegate(double v) { if (setting) return; if (s.Held && !D.Dragging) D.Begin(); f(v); }; s.Done += delegate { if (D.Dragging) D.End(); }; }
        int cardFor = -9;
        void Cards()
        {
            var t = Map.Tool; int key = t == Tool.Shape && Map.Selected >= 0 ? (Sh.Live != null && Sh.Live.On ? 101 : 100) : (int)t + (D.Has ? 10 : 0); if (key != cardFor)
            {
                cardFor = key; bar.Children.Clear(); tiles.Clear(); sTight = sLean = sLong = sWide = sHills = null; TextBlock none; card.Padding = t == Tool.Piece ? new Thickness(7) : new Thickness(14, 7, 14, 7);
                if (key >= 100)
                {
                    bar.Children.Add(cardTitle = Ui.Title("", 21, Ui.White));
                    sTight = Row(S.Get("card.bend"), S.Get("card.tight"), S.Get("card.wide"), out none); Hold(sTight, delegate(double v) { int id = Map.Selected; D.Reshape(delegate(Shape c) { var n = c.Find(id); if (n != null) n.R = 20 * Math.Pow(30, v); }, id, true, "tight" + id); });
                    sLean = Row(S.Get("card.lean"), null, null, out sLeanText); ((StackPanel)sLean.Parent).Width = 110; Hold(sLean, delegate(double v) { int id = Map.Selected; D.Reshape(delegate(Shape c) { var n = c.Find(id); if (n != null) n.Bank = Math.Round(v * Shape.MaxBank * 2) / 2; }, id, true, "lean" + id); });
                    if (Sh.Live != null && Sh.Live.On) { var here = new Btn("wheel", S.Get("card.here"), Kind.Bare) { Margin = new Thickness(12, 0, 0, 0) }; here.Click += delegate { double s = D.L.Apex(Map.Selected); Sh.Live.DriveFrom(D.S.Closed ? D.L.Wrap(s - 160) : Math.Max(0, s - 160)); }; bar.Children.Add(here); }
                    var bin = new Btn("bin", null, Kind.Bare) { Tip = S.Get("card.remove"), Margin = new Thickness(8, 0, -8, 0) }; bin.Click += Map.Remove; bar.Children.Add(bin);
                }
                else if (t == Tool.Shape)
                {
                    sLong = Row(S.Get("card.length"), null, null, out sLongText); Hold(sLong, delegate(double v) { D.Resize(1500 * Math.Pow(8, v)); }); var turn = new Btn("redo", S.Get("card.turn"), Kind.Bare) { Margin = new Thickness(12, 0, -8, 0) }; turn.Click += delegate { if (!D.Turn()) Sh.Say(S.Get("say.noroom")); }; bar.Children.Add(turn);
                }
                else if (t == Tool.Draw)
                {
                    var p = new Pick(null, new[] { S.Get("card.loop"), S.Get("card.oneway") }, Kind.Quiet) { At = Map.OneWay ? 1 : 0, Background = Ui.Clear, Margin = new Thickness(-7, 0, -7, 0) }; p.Chosen += delegate(int i) { Map.OneWay = i == 1; }; bar.Children.Add(p);
                }
                else if (t == Tool.Width) { sWide = Row(S.Get("card.allwidth"), null, null, out sWideText); Hold(sWide, delegate(double v) { D.WidthAll(Math.Round((Shape.MinWidth + v * (Shape.MaxWidth - Shape.MinWidth)) * 2) / 2); }); }
                else if (t == Tool.Hills) { sHills = Row(S.Get("card.allhills"), S.Get("card.flat"), S.Get("card.steep"), out sHillsText); Hold(sHills, delegate(double v) { D.Roll(v); }); }
                else foreach (var piece in Piece.All) { var q = piece; var tile = new PieceTile(piece) { On = Map.Carried == piece }; tile.Click += delegate { Carry(q); }; tiles.Add(tile); bar.Children.Add(tile); }
            }
            Cards2();
        }
        TextBlock sLeanText;
        void Cards2()
        {
            if (!D.Has || D.L == null) return; setting = true;
            if (sTight != null) { var n = D.S.Find(Map.Selected); if (n != null) { int k = D.Number(n.Id); cardTitle.Text = k > 0 ? string.Format(S.Get("card.corner"), k) : S.Get("card.bend"); if (!sTight.Held) sTight.Value = Math.Log(Math.Max(20, D.L.Radius(n.Id)) / 20) / Math.Log(30); if (!sLean.Held) sLean.Value = n.Bank / Shape.MaxBank; sLeanText.Text = n.Bank.ToString("0.#") + "°"; } }
            if (sLong != null) { if (!sLong.Held) sLong.Value = Math.Log(D.L.Length / 1500) / Math.Log(8); sLongText.Text = Ui.Km(D.R.Length); }
            if (sWide != null) { double w = 0; if (D.S.W.Length > 0) { foreach (double q in D.S.W) w += q; w /= D.S.W.Length; } else w = 13.5; if (!sWide.Held) sWide.Value = (w - Shape.MinWidth) / (Shape.MaxWidth - Shape.MinWidth); sWideText.Text = w.ToString("0.0") + " " + S.Get("unit.m"); }
            if (sHills != null) { if (!sHills.Held) sHills.Value = D.Hilly; }
            setting = false;
        }

        // ---- a place on the road, without the mouse: LB and RB or , and . go along it, the cross changes what is there ------------
        double spot = -1;
        public bool Placed { get { return D.Has && D.L != null && (Map.Tool == Tool.Shape ? Map.Selected >= 0 : Map.Tool != Tool.Draw && spot >= 0); } }
        public void Along(int d)
        {
            if (!D.Has || D.L == null || View.Riding) return; if (Map.Tool == Tool.Draw) Use(Tool.Shape); if (Map.Tool == Tool.Shape) { Map.Next(d); if (Map.Selected >= 0) Watch(D.L.Apex(Map.Selected)); return; }
            double l = D.L.Length, s = spot < 0 ? D.L.Line : spot + d * Math.Max(40, l / 60); At(D.S.Closed ? D.L.Wrap(s) : Math.Max(0, Math.Min(l, s))); Map.See(spot); Watch(spot);
        }
        void At(double s) { spot = s; Map.Over = Hills.Over = View.Over = s; if (Map.Tool == Tool.Piece && s >= 0) Map.DemoPiece(s / D.L.Length); else Map.DemoPiece(-1); Map.InvalidateVisual(); Hills.InvalidateVisual(); View.Again(); }
        void Watch(double s) { if (shown > 0) View.GoTo(s, Math.Min(View.Away, 230), false); }
        public void Leave() { if (Map.Tool == Tool.Shape) Map.Choose(-1); else At(-1); }
        public void Nudge(int x, int y)
        {
            var t = Map.Tool; if (t == Tool.Shape) { if (shown != 2) { Map.Nudge(x, y); return; } double a = View.Facing * Math.PI / 180; Map.Nudge(Math.Cos(a) * y - Math.Sin(a) * x, -Math.Sin(a) * y - Math.Cos(a) * x); return; }
            if (t == Tool.Width && x != 0) D.Widen(spot, Builder.Width(D.L, spot) + x * 0.4, 150); else if (t == Tool.Hills && y != 0) D.Raise(spot, y * 0.6, 260); else if (t == Tool.Piece && x != 0) { int i = Array.IndexOf(Piece.All, Map.Carried); Carry(Piece.All[(i + x + Piece.All.Length) % Piece.All.Length]); } At(Math.Min(spot, D.L.Length));
        }
        // The piece in hand, put down at the place.
        public bool PutDown() { if (Map.Tool != Tool.Piece || !Placed) return false; double s = spot; Map.DropHere(s); At(D.L == null ? -1 : Math.Min(s, D.L.Length)); return true; }

        // ---- the keyboard, wherever it is on this page ----------------------------------------------------------------------------
        public bool Key2(KeyEventArgs e)
        {
            bool ctrl = (Keyboard.Modifiers & ModifierKeys.Control) != 0, shift = (Keyboard.Modifiers & ModifierKeys.Shift) != 0; if (ctrl)
            {
                if (e.Key == Key.Z) { if (shift) D.Redo(); else D.Undo(); return true; } if (e.Key == Key.Y) { D.Redo(); return true; } if (e.Key == Key.D0 || e.Key == Key.NumPad0) { Map.Fit(); View.Whole(false); return true; }
                if (e.Key == Key.OemPlus || e.Key == Key.Add) { Map.Closer(1.25, new Point(Map.ActualWidth / 2, Map.ActualHeight / 2)); return true; } if (e.Key == Key.OemMinus || e.Key == Key.Subtract) { Map.Closer(0.8, new Point(Map.ActualWidth / 2, Map.ActualHeight / 2)); return true; } return false;
            }
            if (Keyboard.FocusedElement is TextBox || (Keyboard.Modifiers & ModifierKeys.Alt) != 0) return false; int n = e.Key >= Key.D1 && e.Key <= Key.D5 ? e.Key - Key.D1 : e.Key >= Key.NumPad1 && e.Key <= Key.NumPad5 ? e.Key - Key.NumPad1 : -1; if (n == 0 || n > 0 && D.Has) { Use((Tool)n); return true; }
            if (Placed && Keyboard.FocusedElement is MapView)
            {
                int x = e.Key == Key.Right ? 1 : e.Key == Key.Left ? -1 : 0, y = e.Key == Key.Up ? 1 : e.Key == Key.Down ? -1 : 0; if (x != 0 || y != 0) { Nudge(x, y); return true; } if (e.Key == Key.Enter && PutDown()) return true; if (e.Key == Key.Escape && !D.Dragging) { Leave(); return true; }
            }
            if (e.Key == Key.R && D.Has) { View.Ride(); return true; } if (e.Key == Key.Tab && ctrl) { Show((shown + 1) % 3); return true; } if (e.Key == Key.F11) return false; return false;
        }
    }
}
