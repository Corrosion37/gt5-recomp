// GT5 Course Maker: what the window holds: the start screen or the editor, small windows over them, a line of news at the bottom.
// It works without a window too (pictures, checks).
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Gt5CourseMaker
{
    // A road drawn on a piece of paper, with its name below.
    class Sheet : FrameworkElement, ITap
    {
        public void Tap() { if (Click != null) Click(); }
        Geometry road; Point start; Vector along; double x0, y0, x1, y1; public string Word = "", Sub = ""; public bool On, Plain; public ImageSource Picture; public event Action Click, Bin; public bool CanBin; bool binHot; double lineW = 7; public string Sign;
        public Sheet() { Cursor = Cursors.Hand; Focusable = true; FocusVisualStyle = null; SnapsToDevicePixels = true; GotKeyboardFocus += delegate { InvalidateVisual(); }; LostKeyboardFocus += delegate { InvalidateVisual(); }; }
        public Sheet Road(StoredRoad r) { if (r == null || r.N < 3) return this; var l = new List<Point>(); for (int i = 0; i < r.N; i += 2) l.Add(new Point(r.Rows[i][6], r.Rows[i][8])); return Points(l, r.Closed, r.StartDistance / Math.Max(1, r.Length)); }
        public Sheet Points(List<Point> l, bool closed, double at)
        {
            if (l.Count < 3) return this; x0 = y0 = 1e9; x1 = y1 = -1e9; foreach (var p in l) { x0 = Math.Min(x0, p.X); x1 = Math.Max(x1, p.X); y0 = Math.Min(y0, p.Y); y1 = Math.Max(y1, p.Y); } var g = new StreamGeometry(); using (var c = g.Open()) { c.BeginFigure(l[0], false, closed); for (int i = 1; i < l.Count; i++) c.LineTo(l[i], true, true); } g.Freeze(); road = g; int k = Math.Max(0, Math.Min(l.Count - 2, (int)(at * l.Count))); start = l[k]; along = l[Math.Min(l.Count - 1, k + 3)] - l[Math.Max(0, k - 3)]; if (along.Length > 0) along.Normalize(); InvalidateVisual(); return this;
        }
        public Sheet Say(string name, string sub) { Word = name; Sub = sub; System.Windows.Automation.AutomationProperties.SetName(this, name); InvalidateVisual(); return this; }
        double Foot { get { return Word == "" ? 0 : Sub == "" ? 32 : 48; } }
        Rect BinAt { get { return new Rect(ActualWidth - 36, 8, 28, 28); } }
        protected override void OnMouseEnter(MouseEventArgs e) { InvalidateVisual(); }
        protected override void OnMouseLeave(MouseEventArgs e) { binHot = false; InvalidateVisual(); }
        protected override void OnMouseMove(MouseEventArgs e) { bool h = CanBin && BinAt.Contains(e.GetPosition(this)); if (h != binHot) { binHot = h; InvalidateVisual(); } }
        protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e) { e.Handled = true; if (CanBin && BinAt.Contains(e.GetPosition(this))) { if (Bin != null) Bin(); } else if (Click != null) Click(); }
        protected override void OnKeyDown(KeyEventArgs e) { if (e.Key == Key.Enter || e.Key == Key.Space) { e.Handled = true; if (Click != null) Click(); } else if (e.Key == Key.Delete && CanBin && Bin != null) { e.Handled = true; Bin(); } }
        protected override void OnRender(DrawingContext g)
        {
            double w = ActualWidth, h = ActualHeight - Foot; if (w < 20 || h < 20) return; bool hot = IsMouseOver && !Plain; var clip = new RectangleGeometry(new Rect(0, 0, w, h), 10, 10); g.DrawRectangle(Ui.Clear, null, new Rect(0, 0, w, ActualHeight)); g.PushClip(clip);
            if (Picture != null) { double k = Math.Max(w / Picture.Width, h / Picture.Height), pw = Picture.Width * k, ph = Picture.Height * k; g.DrawImage(Picture, new Rect((w - pw) / 2, (h - ph) / 2, pw, ph)); }
            else
            {
                g.DrawRectangle(Ui.Paper, null, new Rect(0, 0, w, h)); g.DrawRectangle(MapView.Grain(), null, new Rect(0, 0, w, h)); if (Sign != null) { g.PushTransform(new TranslateTransform(w / 2 - 22, h / 2 - 22)); g.PushTransform(new ScaleTransform(44 / 24.0, 44 / 24.0)); g.DrawGeometry(null, Ui.Line2(Ui.CInk, 2), Geometry.Parse("M12,4 V20 M4,12 H20")); g.Pop(); g.Pop(); }
                if (road != null)
                {
                    double pad = Math.Max(16, Math.Min(w, h) * 0.13), k = Math.Min((w - 2 * pad) / Math.Max(1, x1 - x0), (h - 2 * pad) / Math.Max(1, y1 - y0)), cx = (x0 + x1) / 2, cy = (y0 + y1) / 2; lineW = Math.Max(5, Math.Min(11, Math.Min(w, h) / 24)); var m = new MatrixTransform(k, 0, 0, k, w / 2 - cx * k, h / 2 - cy * k); g.PushTransform(m);
                    g.DrawGeometry(null, new Pen(Ui.Ink, lineW / k) { LineJoin = PenLineJoin.Round, StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round }, road); g.DrawGeometry(null, new Pen(Ui.Paper, lineW * 0.13 / k) { DashStyle = new DashStyle(new[] { 7.0, 6.0 }, 0) }, road); g.Pop();
                    var p = new Point(w / 2 + (start.X - cx) * k, h / 2 + (start.Y - cy) * k); var n = new Vector(-along.Y, along.X) * lineW; g.DrawLine(new Pen(Ui.Red, Math.Max(3, lineW * 0.45)) { StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round }, p - n, p + n);
                }
            }
            g.Pop(); if (On || hot || IsKeyboardFocused && Btn.Keys) g.DrawRoundedRectangle(null, new Pen(On ? Ui.Red : Ui.White, 3), new Rect(1.5, 1.5, w - 3, h - 3), 9, 9);
            if (hot && CanBin) { var b = BinAt; g.DrawRoundedRectangle(binHot ? Ui.Red : Ui.Ink, null, b, 7, 7); g.PushTransform(new TranslateTransform(b.X + 5, b.Y + 5)); g.PushTransform(new ScaleTransform(0.75, 0.75)); g.DrawGeometry(null, Ui.Line2(Colors.White, 1.9), Geometry.Parse("M5,7 H19 M9.6,7 V4.6 H14.4 V7 M7,7 L7.8,19.6 H16.2 L17,7")); g.Pop(); g.Pop(); }
            if (Word != "") { var t = Ui.Write(Word, 18, Ui.White, true); t.MaxTextWidth = w; t.MaxLineCount = 1; t.Trimming = TextTrimming.CharacterEllipsis; g.DrawText(t, new Point(1, h + 7)); } if (Sub != "") { var t = Ui.Write(Sub, 12.5, Ui.Dim, false); t.SetFontWeight(FontWeights.Normal); t.MaxTextWidth = w; t.MaxLineCount = 1; t.Trimming = TextTrimming.CharacterEllipsis; g.DrawText(t, new Point(1, h + 29)); }
        }
        protected override System.Windows.Automation.Peers.AutomationPeer OnCreateAutomationPeer() { return new System.Windows.Automation.Peers.FrameworkElementAutomationPeer(this); }
    }

    class Shell : Grid
    {
        public readonly Doc D = new Doc(); public readonly Prefs Pref; public readonly Editor Ed; public readonly StartPage First; public readonly Live Live; readonly Grid over = new Grid { Visibility = Visibility.Collapsed }, toast = new Grid(); readonly Border toastBox; readonly StackPanel toastIn = new StackPanel { Orientation = Orientation.Horizontal }; readonly DispatcherTimer toastOff = new DispatcherTimer { Interval = TimeSpan.FromSeconds(6) }, keep = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1) }; FrameworkElement shownDialog; Action onEscape; int keptVersion = -1, seenVersion = -1; TrackProject keptP; public Window Win; public event Action TitleChanged; IInputElement before;

        public Shell(Prefs pref)
        {
            Pilot = new Pilot(this);
            Pref = pref; Ui.Bars(this); Background = Ui.Bg; System.Windows.Documents.TextElement.SetFontFamily(this, Ui.Font); UseLayoutRounding = true; TextOptions.SetTextFormattingMode(this, TextFormattingMode.Ideal); if (S.Lang == "zh") { TextOptions.SetTextHintingMode(this, TextHintingMode.Animated); TextOptions.SetTextRenderingMode(this, TextRenderingMode.Grayscale); } D.Blank(Theme.Find(pref.Get("theme", "toscana")));
            Ed = new Editor(this) { Visibility = Visibility.Collapsed }; First = new StartPage(this); Live = new Live(this); Children.Add(Ed); Children.Add(First);
            toastBox = new Border { Background = Ui.Fix(Ui.Rgb(0x302D29)), CornerRadius = new CornerRadius(10), Padding = new Thickness(16, 0, 8, 0), Height = 46, Child = toastIn, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(0, 0, 0, 132), Visibility = Visibility.Collapsed }; Children.Add(toastBox); toastOff.Tick += delegate { Quiet(); };
            over.Background = Ui.Fix(Color.FromArgb(182, 8, 7, 6)); over.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e) { if (e.OriginalSource == over && onEscape != null) onEscape(); }; Children.Add(over);
            D.Changed += delegate { if (D.P.Theme != Pref.Get("theme", "")) Pref.Set("theme", D.P.Theme); if (TitleChanged != null) TitleChanged(); }; D.Loaded += delegate { if (TitleChanged != null) TitleChanged(); };
            keep.Tick += delegate { Keep(false); if (File.Exists(Prefs.OpenFile)) try { string f = File.ReadAllText(Prefs.OpenFile, Encoding.UTF8).Trim(); File.Delete(Prefs.OpenFile); Open(f); } catch { } }; if (!Program.Pictures) keep.Start();
            Focusable = true; FocusVisualStyle = null; PreviewKeyDown += Keys; PreviewMouseDown += delegate { Btn.Keys = false; }; AllowDrop = true; DragOver += delegate(object s, DragEventArgs e) { e.Effects = Dropped(e) != null ? DragDropEffects.Copy : DragDropEffects.None; e.Handled = true; }; Drop += delegate(object s, DragEventArgs e) { string f = Dropped(e); if (f != null) Open(f); e.Handled = true; };
        }
        static string Dropped(DragEventArgs e) { var f = e.Data.GetData(DataFormats.FileDrop) as string[]; return f != null && f.Length > 0 ? f[0] : null; }
        static bool IsPicture(string f) { string e = Path.GetExtension(f).ToLowerInvariant(); return e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".bmp" || e == ".gif" || e == ".tif" || e == ".tiff" || e == ".webp"; }

        // ---- pages -------------------------------------------------------------------------------------------------------------------
        public bool Editing { get { return Ed.Visibility == Visibility.Visible; } }
        public void Home() { Keep(true); Live.Stop(); Ed.View.StopRide(); Ed.Visibility = Visibility.Collapsed; First.Visibility = Visibility.Visible; First.Fill(); if (TitleChanged != null) TitleChanged(); First.Focus(); }
        public void Edit() { First.Visibility = Visibility.Collapsed; Ed.Visibility = Visibility.Visible; Close(); if (TitleChanged != null) TitleChanged(); Ed.UpdateLayout(); Ed.Map.Fit(); Ed.Map.Focus(); }
        public void New() { Keep(true); D.Blank(Theme.Usable(Pref.Get("theme", "toscana"))); Edit(); }
        public void Take(Shape s, string title, uint seed, string circuit) { Keep(true); D.Use(s, Theme.Usable(Pref.Get("theme", "toscana")), title, seed, circuit); Edit(); Keep(true); }
        public void Open(Kept k) { Keep(true); var p = k.P.Clone(); if (k.Track != null) p.Origin = k.Folder.TitleId + "/" + k.Track.Name; D.Open(p, k.File); Edit(); }
        public void Open(string file)
        {
            try
            {
                if (IsPicture(file)) { From(file); return; } string full = Path.GetFullPath(file); Keep(true); var p = Reader.Any(full); bool mine = full.StartsWith(Path.GetFullPath(Library.Dir), StringComparison.OrdinalIgnoreCase); D.Open(p, mine ? full : null); Edit(); if (!mine) { D.File = null; keptP = null; keptVersion = -1; Keep(true); }
            }
            catch (Exception e) { Trouble(string.Format(S.Get("err.open"), Path.GetFileName(file), Plain(e))); }
        }
        public void OpenAsk() { string f = AskFile(S.Get("dlg.open"), S.Get("dlg.openfilter")); if (f != null) Open(f); }
        public void From(string picture) { new PictureBox2(this).Show(picture); }

        // The track in work is written down by itself, a moment after each change.
        public void Keep(bool now)
        {
            if (now && Editing) Ed.Named(); if (Program.Pictures || !D.Has || D.Dragging || D.OnlyLaid) return; if (ReferenceEquals(D.P, keptP) && D.Version == keptVersion) return; if (!now && D.Version != seenVersion) { seenVersion = D.Version; return; } if (D.File != null && keptP == null && !D.CanUndo && !D.CanRedo) { keptP = D.P; keptVersion = D.Version; return; }
            if (D.File == null && D.Kept && D.P.Origin != "" && !D.CanUndo) return;                       // looked at one of the game's tracks and changed nothing
            try { if (D.File == null) D.File = Library.NewFile(); Library.Write(D.File, D.P); keptP = D.P; keptVersion = D.Version; } catch (Exception e) { if (now) Say(Plain(e)); }
        }
        public void Loaded2() { keptP = null; keptVersion = -1; }

        // ---- news --------------------------------------------------------------------------------------------------------------------------
        public void Say(string s) { bool undo = s.StartsWith("undo:"); Say(undo ? s.Substring(5) : s, undo ? S.Get("ed.undo") : null, undo ? new Action(D.Undo) : null); }
        public void Say(string s, string button, Action does)
        {
            toastIn.Children.Clear(); var t = Ui.Bold(s, 14, Ui.White); t.Margin = new Thickness(0, 0, 8, 0); t.MaxWidth = 760; toastIn.Children.Add(t); if (button != null) { var b = new Btn(null, button, Kind.Bare) { Height = 34 }; b.Click += delegate { Quiet(); does(); }; toastIn.Children.Add(b); } double view = Editing && Ed.Shown == 1 ? Ed.View.ActualWidth : 0; toastBox.Margin = new Thickness(view > 0 ? 84 : 0, 0, view, 132);      /* on the map, between its scale and its button */ toastBox.Visibility = Visibility.Visible; toastBox.Opacity = 0; Ui.Fade(toastBox, 1, 140); toastOff.Stop(); if (!Program.Pictures) toastOff.Start();
        }
        public void Quiet() { toastOff.Stop(); toastBox.Visibility = Visibility.Collapsed; }
        public static string Plain(Exception e) { if (e is UnauthorizedAccessException) return S.Get("err.denied"); return e.Message; }
        public void Trouble(Exception e) { Trouble(string.Format(S.Get("err.general"), e.Message)); }
        public void Trouble(string s) { Ask(S.Get("app.name"), s, new[] { S.Get("btn.ok") }, 0, null); }

        // ---- small windows over the page -------------------------------------------------------------------------------------------------------
        public void Show(FrameworkElement card, Action escape) { if (shownDialog == null) before = Keyboard.FocusedElement; Quiet(); over.Children.Clear(); shownDialog = card; onEscape = escape ?? new Action(Close); card.HorizontalAlignment = HorizontalAlignment.Center; card.VerticalAlignment = VerticalAlignment.Center; card.MaxWidth = 1240; var old = card.Parent as Viewbox; if (old != null) old.Child = null; over.Children.Add(new Viewbox { Stretch = Stretch.Uniform, StretchDirection = StretchDirection.DownOnly, Child = card, Margin = new Thickness(12) });      /* a small window: smaller, never cut off */ over.Visibility = Visibility.Visible; over.Opacity = 0; Ui.Fade(over, 1, 110); KeyboardNavigation.SetTabNavigation(over, KeyboardNavigationMode.Cycle); if (!Program.Pictures) card.Focus(); }
        public void Close() { if (shownDialog == null) return; shownDialog = null; over.Children.Clear(); over.Visibility = Visibility.Collapsed; if (Ed.Visibility == Visibility.Visible) Ed.Map.Focus(); else if (before != null) before.Focus(); }
        public bool Asking { get { return shownDialog != null; } }
        public Card Box(string title, double width) { var c = new Card(24) { Width = width, Focusable = true, FocusVisualStyle = null, Background = Ui.Fix(Ui.Rgb(0x1B1917)) }; if (title != null) { var h = new DockPanel { Margin = new Thickness(0, -6, -8, 14) }; var x = new Btn("close", null, Kind.Bare) { Tip = S.Get("btn.close") }; x.Click += delegate { if (onEscape != null) onEscape(); }; DockPanel.SetDock(x, Dock.Right); h.Children.Add(x); h.Children.Add(Ui.Title(title, 30, Ui.White)); c.In.Children.Add(h); } return c; }
        public static StackPanel Foot(params Btn[] b) { var p = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 20, 0, 0) }; foreach (var x in b) { x.Margin = new Thickness(8, 0, 0, 0); p.Children.Add(x); } return p; }
        public void Ask(string title, string text, string[] buttons, int main, Action<int> then)
        {
            var c = Box(title, 480); var t = Ui.Label(text, 14.5, Ui.Text); t.TextWrapping = TextWrapping.Wrap; t.LineHeight = 21; c.In.Children.Add(t); var l = new List<Btn>(); for (int i = 0; i < buttons.Length; i++) { int n = i; var b = new Btn(null, buttons[i], i == main ? Kind.White : Kind.Quiet); b.Click += delegate { Close(); if (then != null) then(n); }; l.Add(b); } c.In.Children.Add(Foot(l.ToArray())); Show(c, delegate { Close(); if (then != null) then(-1); });
        }
        public void Type(string title, string text, string button, Action<string> then)
        {
            var c = Box(title, 420); var b = Field(text, 40); c.In.Children.Add(b); var ok = new Btn(null, button, Kind.White); ok.Click += delegate { string s = ((TextBox)b.Child).Text.Trim(); Close(); then(s); }; c.In.Children.Add(Foot(ok)); Show(c, null); ((TextBox)b.Child).KeyDown += delegate(object s, KeyEventArgs e) { if (e.Key == Key.Enter) { e.Handled = true; ok.Press(); } }; ((TextBox)b.Child).SelectAll(); ((TextBox)b.Child).Focus();
        }
        public static Border Field(string text, int max) { var t = new TextBox { Text = text, FontSize = 16, Foreground = Ui.White, Background = Ui.Clear, BorderThickness = new Thickness(0), CaretBrush = Ui.White, SelectionBrush = Ui.Red, MaxLength = max, Padding = new Thickness(8, 0, 8, 0), VerticalContentAlignment = VerticalAlignment.Center, FocusVisualStyle = null }; return new Border { Child = t, Height = 42, Background = Ui.Fix(Ui.Rgb(0x302D29)), CornerRadius = new CornerRadius(8) }; }

        // ---- the "..." list --------------------------------------------------------------------------------------------------------------------------
        public void More(FrameworkElement at)
        {
            var list = new StackPanel { MinWidth = 230 }; var pop = new System.Windows.Controls.Primitives.Popup { PlacementTarget = at, Placement = System.Windows.Controls.Primitives.PlacementMode.Bottom, StaysOpen = false, AllowsTransparency = true, VerticalOffset = 6, Child = new Border { Background = Ui.Fix(Ui.Rgb(0x2C2926)), CornerRadius = new CornerRadius(10), Padding = new Thickness(6), Child = list } };
            foreach (var it in MoreItems()) { var i = it; if (i == null) { list.Children.Add(new Border { Height = 1, Background = Ui.Fix(Ui.Rgb(0x3C3833)), Margin = new Thickness(8, 5, 8, 5) }); continue; } var b = new Btn(i.Item1, i.Item2, Kind.Bare) { HorizontalAlignment = HorizontalAlignment.Stretch, Height = 36 }; ((StackPanel)b.Child).HorizontalAlignment = HorizontalAlignment.Left; b.IsEnabled = i.Item3 != null; b.Click += delegate { pop.IsOpen = false; i.Item3(); }; list.Children.Add(b); }
            menu = list; menuPop = pop; list.PreviewKeyDown += Keys; pop.Closed += delegate { if (menu == list) { menu = null; menuPop = null; if (!Asking && Btn.Keys) Go(at); } }; pop.IsOpen = true; if (Btn.Keys) { list.UpdateLayout(); Go(Stops.First(list)); }
        }
        internal List<Tuple<string, string, Action>> MoreItems()
        {
            Func<Action, Action> has = delegate(Action a) { return D.Has ? a : null; }; return new List<Tuple<string, string, Action>> { Tuple.Create("plus", S.Get("mo.new"), new Action(Home)), Tuple.Create("folder", S.Get("mo.open"), new Action(OpenAsk)), Tuple.Create("save", S.Get("mo.saveas"), has(SaveAs)), null, Tuple.Create("share", S.Get("mo.share"), has(Share)), Tuple.Create("picture", S.Get("mo.picture"), has(Picture)), null, Tuple.Create("wheel", S.Get("mo.author"), has(Author)), Tuple.Create("eye", S.Get("mo.keys"), new Action(KeysBox)) };
        }
        string AskFile(string title, string filter) { var d = new Microsoft.Win32.OpenFileDialog { Title = title, Filter = filter }; return d.ShowDialog(Win) == true ? d.FileName : null; }
        public string AskPicture() { return AskFile(S.Get("pic.title"), S.Get("dlg.pictures")); }
        string AskSave(string title, string filter, string ext) { string n = D.Name; foreach (char c in Path.GetInvalidFileNameChars()) n = n.Replace(c, ' '); var d = new Microsoft.Win32.SaveFileDialog { Title = title, Filter = filter, DefaultExt = ext, FileName = n.Trim() + ext, OverwritePrompt = true }; return d.ShowDialog(Win) == true ? d.FileName : null; }
        void SaveAs() { string f = AskSave(S.Get("mo.saveas"), S.Get("dlg.filter"), ".gt5track"); if (f == null) return; try { Library.Write(f, D.P); Say(string.Format(S.Get("st.saved"), Path.GetFileName(f))); } catch (Exception e) { Trouble(string.Format(S.Get("err.save"), Path.GetFileName(f), Plain(e))); } }
        void Share() { string f = AskSave(S.Get("mo.share"), S.Get("dlg.zip"), ".zip"); if (f == null) return; try { var l = GameStore.Folders(); var p = GameSave.ForGame(D.P, l.Count > 0 ? l[0] : null); if (p.Title == "") p.Title = D.Name; TrackZip.Write(f, p); Say(string.Format(S.Get("st.saved"), Path.GetFileName(f))); } catch (Exception e) { Trouble(string.Format(S.Get("err.save"), Path.GetFileName(f), Plain(e))); } }
        void Author() { Type(S.Get("mo.author"), D.P.Author, S.Get("btn.ok"), delegate(string s) { D.Set(delegate(TrackProject p) { p.Author = s; }, null); }); }
        // The 3D view as a picture, 1920 x 1080 with the track's name.
        void Picture()
        {
            string f = AskSave(S.Get("mo.picture"), S.Get("dlg.png"), ".png"); if (f == null) return; try { var b = Ed.View.Photo(1920, 1080); using (var s = File.Create(f)) { var e = new PngBitmapEncoder(); e.Frames.Add(BitmapFrame.Create(b)); e.Save(s); } Say(string.Format(S.Get("st.saved"), Path.GetFileName(f))); } catch (Exception e) { Trouble(string.Format(S.Get("err.save"), Path.GetFileName(f), Plain(e))); }
        }
        public void KeysBox()
        {
            var c = Box(S.Get("mo.keys"), 1080); var two = new Grid(); two.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.15, GridUnitType.Star) }); two.ColumnDefinitions.Add(new ColumnDefinition()); c.In.Children.Add(two); var pads = KeysOf("keys.pad", "pad.list", 130); SetColumn(pads, 1); two.Children.Add(KeysOf("keys.board", "keys.list", 180)); two.Children.Add(pads);
            var t = Ui.Label(S.Get("about.text"), 12, Ui.Dim); t.TextWrapping = TextWrapping.Wrap; t.Margin = new Thickness(0, 18, 0, 0); c.In.Children.Add(t); Show(c, null);
        }
        static StackPanel KeysOf(string head, string list, double wide)
        {
            var o = new StackPanel(); var h = Ui.Title(S.Get(head), 21, Ui.White); h.Margin = new Thickness(0, 0, 0, 8); o.Children.Add(h); var g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(wide) }); g.ColumnDefinitions.Add(new ColumnDefinition()); int r = 0; foreach (var line in S.Get(list).Split('\n')) { var p = line.Split('|'); if (p.Length < 2) continue; g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(27) }); var a = Ui.Bold(p[0], 13.5, Ui.White); var b = Ui.Label(p[1], 13.5, Ui.Dim); SetRow(a, r); SetRow(b, r); SetColumn(b, 1); g.Children.Add(a); g.Children.Add(b); r++; } o.Children.Add(g); return o;
        }

        // ---- the places -------------------------------------------------------------------------------------------------------------------------------------
        int placesTurn;
        public void Places()
        {
            var c = Box(S.Get("pl.title"), 1080); var g = new System.Windows.Controls.Primitives.UniformGrid { Columns = 4 }; c.In.Children.Add(g); var road = D.R; var made = D; if (road == null) { var s = Lines.Dice(11, 4, 0.5); var d = new Doc(); d.Use(s, Theme.All[0], "", 11); road = d.R; made = d; } int turn = ++placesTurn; uint seed = D.P.Seed; int minutes = D.P.StartMinutes; var tiles = new List<Sheet>();
            var all = Theme.Ready; foreach (var th in all) { var t = th; var s = new Sheet { Height = 172, Margin = new Thickness(6, 4, 6, 8), On = t == D.T }.Say(t.Name, ""); s.Picture = Blankie; s.Click += delegate { Close(); D.Set(delegate(TrackProject p) { p.Theme = t.Code; if (t.Snow <= 0 && p.Weather == 3) p.Weather = 1; }, "place"); }; tiles.Add(s); g.Children.Add(s); } Show(c, null);
            Action<int> make = delegate(int i) { StoredRoad there = null; try { there = made.In(all[i]); } catch { } var b = PlacePicture(there ?? road, all[i], seed, minutes, 480, 270); if (b == null) return; if (Program.Pictures) { tiles[i].Picture = b; tiles[i].InvalidateVisual(); } else Dispatcher.BeginInvoke(new Action(delegate { tiles[i].Picture = b; tiles[i].InvalidateVisual(); })); };
            if (Program.Pictures) for (int i = 0; i < all.Length; i++) make(i); else new Thread(delegate() { try { for (int i = 0; i < all.Length && turn == placesTurn; i++) make(i); } catch { } }) { IsBackground = true }.Start();
        }
        static readonly ImageSource Blankie = Make1();
        static ImageSource Make1() { var b = BitmapSource.Create(2, 2, 96, 96, PixelFormats.Bgr32, null, new byte[] { 40, 34, 32, 0, 40, 34, 32, 0, 40, 34, 32, 0, 40, 34, 32, 0 }, 8); b.Freeze(); return b; }
        // The road in that place, seen from beside its start.
        public static BitmapSource PlacePicture(StoredRoad r, Theme t, uint seed, int minutes, int w, int h)
        {
            var v = View3D.Get(); if (!v.Wait()) return null; r = r.Copy(); r.TemplateCode = t.Template; var world = World.Build(r, t, seed, "", true); double x, y, z, dx, dy, dz, k, a, b, c; double s = world.Line - 84; world.On(world.Wrap(s), 1.5, out x, out y, out z, out dx, out dy, out dz, out k); var e = new Eye { X = x, Y = y + 5, Z = z, Fov = 50 }; world.On(world.Line + 60, 0, out x, out y, out z, out a, out b, out c, out k); e.Look(x, y + 3, z);
            var d = v.Now(new Frame { W = w, H = h, Scale = 1.5, Eye = e, World = world, Minutes = t.Within(minutes), Weather = 1 }); if (d == null || !v.Works) return null; var o = BitmapSource.Create(w, h, 96, 96, PixelFormats.Bgr32, null, d, w * 4); o.Freeze(); return o;
        }

        // ---- into the game ---------------------------------------------------------------------------------------------------------------------------------------
        public void SaveToGame() { if (D.Has) new SaveBox(this).Show(); }

        // ---- from control to control: the arrow keys and the controller --------------------------------------------------------------
        StackPanel menu; System.Windows.Controls.Primitives.Popup menuPop; FrameworkElement here; public readonly Pilot Pilot; readonly PadReader pad = new PadReader(); TimeSpan padLast;
        internal FrameworkElement Page2 { get { return Page; } }
        public bool Listed { get { return menu != null; } }
        FrameworkElement Page { get { return menu ?? shownDialog ?? (Editing ? (FrameworkElement)Ed : First); } }
        public FrameworkElement Here { get { var l = Stops.Of(Page); var k = Keyboard.FocusedElement as FrameworkElement; return k != null && l.Contains(k) ? k : here != null && l.Contains(here) ? here : null; } }
        public void Go(FrameworkElement e) { if (e == null) return; Btn.Keys = true; here = e; e.Focus(); e.BringIntoView(); }
        public void Step(int x, int y) { var h = Here; Go(h == null ? Stops.First(Page) : Stops.Next(Page, h, x, y)); }
        public bool Slid(int x) { var s = Here as Slide; if (s == null || x == 0) return false; s.Turn(x); return true; }
        public void Tap() { var t = Here as ITap; if (t == null) { if (!Editing || Asking) Go(Stops.First(Page)); return; } Dispatcher.BeginInvoke(new Action(t.Tap)); }
        public void Back()
        {
            if (menu != null) { menuPop.IsOpen = false; return; } if (Asking) { onEscape(); return; } if (!Editing) return; if (Ed.View.Riding) Ed.View.StopRide(); else if (Ed.Placed) Ed.Leave(); else if (Here != Ed.Map && Here != Ed.View && Here != null) Go(Ed.Shown == 2 && D.Has ? (FrameworkElement)Ed.View : Ed.Map); else Home();
        }
        // The controller is this window's only while it is in front: in the game it steers.
        public void ReadPad() { pad.Start(); CompositionTarget.Rendering += delegate(object s, EventArgs e) { var t = ((RenderingEventArgs)e).RenderingTime; double dt = Math.Min(0.1, (t - padLast).TotalSeconds); if (dt <= 0) return; padLast = t; bool front = Win != null && Win.IsActive; pad.Awake = front; if (front) Pilot.Step(pad.Now, dt); else Pilot.Rest(); }; }

        void Keys(object s, KeyEventArgs e)
        {
            if (e.Key == Key.Tab) Btn.Keys = true; int ax = e.Key == Key.Right ? 1 : e.Key == Key.Left ? -1 : 0, ay = e.Key == Key.Up ? 1 : e.Key == Key.Down ? -1 : 0; var f = Keyboard.FocusedElement;
            if ((ax != 0 || ay != 0) && Keyboard.Modifiers == ModifierKeys.None && !(f is TextBox || f is Slide || f is MapView || f is Stage || f is Strip)) { Step(ax, ay); e.Handled = true; return; }
            if (menu != null) { if (e.Key == Key.Escape) { menuPop.IsOpen = false; e.Handled = true; } return; } if (Editing && !Asking && e.Key == Key.Escape && f is ITap) { Go(Ed.Map); e.Handled = true; return; } if (Asking) { if (e.Key == Key.Escape) { e.Handled = true; onEscape(); } return; } bool ctrl = (Keyboard.Modifiers & ModifierKeys.Control) != 0, shift = (Keyboard.Modifiers & ModifierKeys.Shift) != 0;
            if (ctrl && e.Key == Key.N) { New(); e.Handled = true; } else if (ctrl && e.Key == Key.O) { OpenAsk(); e.Handled = true; } else if (e.Key == Key.F1) { KeysBox(); e.Handled = true; }
            else if (e.Key == Key.F11 && Win != null) { ((Win)Win).Full(); e.Handled = true; }
            else if (ctrl && e.Key == Key.V && !(Keyboard.FocusedElement is TextBox)) { BitmapSource b = null; try { if (Clipboard.ContainsImage()) b = Clipboard.GetImage(); } catch (System.Runtime.InteropServices.ExternalException) { } if (b != null) { new PictureBox2(this).Show(b, ""); e.Handled = true; } }
            else if (Editing)
            {
                if (ctrl && e.Key == Key.S) { if (shift) { if (D.Has) SaveAs(); } else if (D.Has) { Keep(true); Say(S.Get("st.kept")); } e.Handled = true; } else if (ctrl && e.Key == Key.G) { SaveToGame(); e.Handled = true; } else if (ctrl && e.Key == Key.L) { Live.Press(); e.Handled = true; } else if (Ed.Key2(e)) e.Handled = true;
            }
        }
        // The game's files are being written: a window that is closed meanwhile goes when that is done, and stays when it failed.
        public bool Saving, Leaving;
        public void Saved(bool ok) { bool go = Leaving; Leaving = false; if (go && ok && Win != null) Dispatcher.BeginInvoke(new Action(delegate { Win.Close(); })); }
        public void Shut() { pad.Stop(); Keep(true); Live.Close(); keep.Stop(); Ed.View.Close(); }
    }

    class Win : Window
    {
        public readonly Shell Shell; WindowState wasState; bool full;
        [System.Runtime.InteropServices.DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int a, ref int v, int n);
        public Win(string open)
        {
            var prefs = Prefs.Load(); prefs.Apply(this); Background = Ui.Bg; Title = S.Get("app.name"); Library.TakeOld(prefs); Shell = new Shell(prefs) { Win = this }; Content = Shell; Shell.ReadPad(); try { using (var i = System.Drawing.Icon.ExtractAssociatedIcon(System.Reflection.Assembly.GetExecutingAssembly().Location)) if (i != null) Icon = Imaging.CreateBitmapSourceFromHIcon(i.Handle, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions()); } catch { }
            Shell.TitleChanged += delegate { Title = Shell.Editing ? Shell.D.Name + " - " + S.Get("app.name") : S.Get("app.name"); };
            SourceInitialized += delegate { int on = 1; var h = new WindowInteropHelper(this).Handle; try { if (DwmSetWindowAttribute(h, 20, ref on, 4) != 0) DwmSetWindowAttribute(h, 19, ref on, 4); int c = 0x13100F; DwmSetWindowAttribute(h, 35, ref c, 4); } catch { } }; Loaded += delegate { Shell.First.Fill(); int v; if (int.TryParse(prefs.Get("view", "1"), out v) && v >= 0 && v < 3) Shell.Ed.Show(v); if (open != null) Shell.Open(open); LandPass.Start(prefs, Dispatcher, Landed); };
            Closing += delegate(object o, System.ComponentModel.CancelEventArgs e) { if (Shell.Saving) { Shell.Leaving = true; e.Cancel = true; return; } try { Shell.Shut(); prefs.Remember(this); prefs.Save(); } catch { } };
        }
        // The sceneries' land has just been read: not in the middle of a pull.
        void Landed()
        {
            if (Shell.D.Dragging || Mouse.Captured != null) { var t = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(300) }; t.Tick += delegate { t.Stop(); Landed(); }; t.Start(); return; }
            Shell.D.Landed(); Shell.Ed.Map.InvalidateVisual();
        }
        public void Full() { full = !full; if (full) { wasState = WindowState; WindowStyle = WindowStyle.None; WindowState = WindowState.Normal; WindowState = WindowState.Maximized; } else { WindowStyle = WindowStyle.SingleBorderWindow; WindowState = wasState; } }
    }
}
