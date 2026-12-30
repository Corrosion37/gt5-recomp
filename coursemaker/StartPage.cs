// GT5 Course Maker: the first screen: four ways to begin, and the player's tracks. Also the small windows those ways need.
using System;
using System.Collections.Generic;
using System.IO;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;

namespace Gt5CourseMaker
{
    // A way to begin: a drawing with its name.
    class Way : Border, ITap
    {
        public void Tap() { if (Click != null) Click(); }
        public event Action Click; readonly ScaleTransform grow = new ScaleTransform(1, 1); readonly Border pic;
        public Way(string art, string name, string sub)
        {
            Cursor = Cursors.Hand; Focusable = true; FocusVisualStyle = null; Margin = new Thickness(8, 0, 8, 0); System.Windows.Automation.AutomationProperties.SetName(this, name); var p = new StackPanel(); Child = p; var im = Ui.Art(art); pic = new Border { CornerRadius = new CornerRadius(12), BorderThickness = new Thickness(3), BorderBrush = Ui.Clear, Background = im == null ? Ui.Paper : new ImageBrush(im) { Stretch = Stretch.UniformToFill } }; pic.SizeChanged += delegate { if (pic.ActualWidth > 0) pic.Height = pic.ActualWidth * 9 / 16; }; p.Children.Add(pic);
            var t = Ui.Title(name, 25, Ui.White); t.Margin = new Thickness(2, 9, 0, 0); p.Children.Add(t); var u = Ui.Label(sub, 13.5, Ui.Dim); u.Margin = new Thickness(2, 1, 0, 0); p.Children.Add(u);
            MouseEnter += delegate { Edge(); }; MouseLeave += delegate { Edge(); }; GotKeyboardFocus += delegate { Edge(); }; LostKeyboardFocus += delegate { Edge(); }; MouseLeftButtonUp += delegate(object s, MouseButtonEventArgs e) { e.Handled = true; if (Click != null) Click(); }; KeyDown += delegate(object s, KeyEventArgs e) { if (e.Key == Key.Enter || e.Key == Key.Space) { e.Handled = true; if (Click != null) Click(); } };
        }
        void Edge() { pic.BorderBrush = IsMouseOver || IsKeyboardFocused && Btn.Keys ? Ui.Red : Ui.Clear; }
        protected override System.Windows.Automation.Peers.AutomationPeer OnCreateAutomationPeer() { return new System.Windows.Automation.Peers.FrameworkElementAutomationPeer(this); }
    }

    class StartPage : Grid
    {
        readonly Shell sh; readonly WrapPanel mine = new WrapPanel { Margin = new Thickness(-8, 0, -8, 0) }; readonly TextBlock none; int turn; readonly StackPanel body;
        public StartPage(Shell s)
        {
            sh = s; Background = Ui.Bg; Focusable = true; FocusVisualStyle = null; RowDefinitions.Add(new RowDefinition { Height = new GridLength(176) }); RowDefinitions.Add(new RowDefinition());
            var band = new Grid { Background = Ui.Petrol, ClipToBounds = true }; Children.Add(band); var im = Ui.Art("band.jpg"); if (im != null) { band.Children.Add(new System.Windows.Shapes.Rectangle { Fill = new ImageBrush(im) { Viewbox = new Rect(0.01, 0.1, 0.2, 0.6), Stretch = Stretch.UniformToFill } }); band.Children.Add(new Image { Source = im, Width = 640, Stretch = Stretch.Uniform, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, -10, 0, -60) }); } var t = Ui.Title(S.Get("start.title"), 60, Ui.Paper); Ui.At(t, HorizontalAlignment.Left, VerticalAlignment.Center, 40, 0, 0, 4); band.Children.Add(t);
            var scroll = new ScrollViewer { VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false }; SetRow(scroll, 1); Children.Add(scroll); body = new StackPanel { Margin = new Thickness(40, 24, 40, 30), MaxWidth = 1560 }; scroll.Content = body; var ways = new System.Windows.Controls.Primitives.UniformGrid { Rows = 1, Margin = new Thickness(-8, 0, -8, 0) }; body.Children.Add(ways);
            var draw = new Way("draw.jpg", S.Get("way.draw"), S.Get("way.draw.sub")); draw.Click += sh.New; var pic = new Way("picture.jpg", S.Get("way.picture"), S.Get("way.picture.sub")); pic.Click += delegate { string f = sh.AskPicture(); if (f != null) sh.Open(f); }; var real = new Way("real.jpg", S.Get("way.real"), S.Get("way.real.sub")); real.Click += delegate { new RealBox(sh).Show(); }; var dice = new Way("random.jpg", S.Get("way.random"), S.Get("way.random.sub")); dice.Click += delegate { new DiceBox(sh).Show(); }; foreach (var w in new[] { draw, pic, real, dice }) ways.Children.Add(w);
            var head = new DockPanel { Margin = new Thickness(0, 26, 0, 10) }; var open = new Btn("folder", S.Get("start.open"), Kind.Bare); open.Click += sh.OpenAsk; DockPanel.SetDock(open, Dock.Right); head.Children.Add(open); head.Children.Add(Ui.Title(S.Get("start.mine"), 30, Ui.White)); body.Children.Add(head); body.Children.Add(mine); none = Ui.Label(S.Get("start.none"), 14, Ui.Dim); body.Children.Add(none);
        }
        // My tracks: those made here, then those in the game. Read on a thread: the game's may take a moment.
        public void Fill()
        {
            int my = ++turn; if (Program.Pictures) return; new Thread(delegate() { try { var a = Library.All(); var g = Library.InGame(); Dispatcher.BeginInvoke(new Action(delegate { if (my == turn) Show(a, g); })); } catch { } }) { IsBackground = true }.Start();
        }
        public void Show(List<Kept> own, List<Kept> game)
        {
            mine.Children.Clear(); int many = GameStore.Folders().Count; foreach (var k in own) Add(k, S.Get("theme." + k.P.Theme)); foreach (var k in game) Add(k, many > 1 ? k.Folder.Label : S.Get("start.game")); none.Visibility = mine.Children.Count == 0 ? Visibility.Visible : Visibility.Collapsed;
        }
        void Add(Kept k, string where)
        {
            if (k.P.Road == null && k.Track != null) return; var s = new Sheet { Width = 212, Height = 194, Margin = new Thickness(8, 0, 8, 14), CanBin = k.File != null }; if (k.P.Road != null) s.Road(k.P.Road); s.Say(k.Title == "" ? S.Get("app.untitled") : k.Title, (k.P.Road != null ? Ui.Km(k.P.Road.Length) + "  ·  " : "") + where); s.Click += delegate { try { sh.Open(k); } catch (Exception e) { sh.Trouble(e); } };
            s.Bin += delegate { sh.Ask(S.Get("bin.title"), string.Format(S.Get("bin.text"), k.Title == "" ? S.Get("app.untitled") : k.Title), new[] { S.Get("btn.delete"), S.Get("btn.cancel") }, 1, delegate(int i) { if (i != 0) return; try { File.Delete(k.File); if (sh.D.File == k.File) sh.D.File = null; } catch (Exception e) { sh.Say(Shell.Plain(e)); } Fill(); }); }; mine.Children.Add(s);
        }
    }

    // The real circuits, each with its shape.
    class RealBox
    {
        readonly Shell sh; public RealBox(Shell s) { sh = s; }
        public void Show()
        {
            var c = sh.Box(S.Get("way.real"), 1060); var g = new System.Windows.Controls.Primitives.UniformGrid { Columns = 4 }; c.In.Children.Add(g); foreach (var circuit in RealCircuits.All())
            {
                var r = circuit; var l = new List<Point>(); for (int i = 0; i < r.M; i += 2) l.Add(new Point(r.X[i], -r.Y[i])); var s = new Sheet { Height = 196, Margin = new Thickness(8, 4, 8, 12) }.Points(l, true, 0).Say(r.Name, Ui.Km(r.Length) + "  ·  " + r.Country); g.Children.Add(s);
                s.Click += delegate { try { double off; var shape = RealCircuits.ToShape(r, out off); sh.Take(shape, r.Name, 1, r.Id); } catch (Exception e) { sh.Close(); sh.Trouble(e); } };
            }
            var t = Ui.Label(S.Get("rc.credit"), 12, Ui.Dim); t.Margin = new Thickness(8, 6, 0, 0); c.In.Children.Add(t); sh.Show(c, null);
        }
    }

    // The dice: a new circuit with every roll.
    class DiceBox
    {
        readonly Shell sh; uint seed = (uint)Environment.TickCount; readonly Sheet paper = new Sheet { Plain = true, Cursor = Cursors.Arrow, Focusable = false, Height = 420, Width = 620 }; Shape now; readonly Slide km, curvy; readonly TextBlock kmText; readonly Card card;
        public DiceBox(Shell s)
        {
            sh = s; card = sh.Box(S.Get("way.random"), 980); var g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); g.ColumnDefinitions.Add(new ColumnDefinition()); card.In.Children.Add(g); g.Children.Add(paper); var r = new StackPanel { Margin = new Thickness(26, 4, 0, 0) }; Grid.SetColumn(r, 1); g.Children.Add(r);
            var h = new DockPanel(); kmText = Ui.Bold("", 14, Ui.White); DockPanel.SetDock(kmText, Dock.Right); h.Children.Add(kmText); h.Children.Add(Ui.Bold(S.Get("card.length"), 14, Ui.Text)); r.Children.Add(h); km = new Slide(S.Get("card.length")) { Value = 0.55 }; r.Children.Add(km); var h2 = Ui.Bold(S.Get("dice.curvy"), 14, Ui.Text); h2.Margin = new Thickness(0, 16, 0, 0); r.Children.Add(h2); curvy = new Slide(S.Get("dice.curvy")) { Value = 0.5 }; r.Children.Add(curvy); km.Moved += delegate { Roll(false); }; curvy.Moved += delegate { Roll(false); };
            var again = new Btn("dice", S.Get("dice.again"), Kind.Quiet) { Background = Ui.Hot, Height = 46, Margin = new Thickness(0, 26, 0, 0) }; again.Click += delegate { Roll(true); }; r.Children.Add(again); var take = new Btn("check", S.Get("dice.take"), Kind.Red) { Height = 46, Margin = new Thickness(0, 10, 0, 0) }; take.Click += delegate { if (now != null) sh.Take(now, "", seed, null); }; r.Children.Add(take); Roll(false);
            card.KeyDown += delegate(object o, KeyEventArgs e) { if (e.Key == Key.R) { Roll(true); e.Handled = true; } };
        }
        public void Roll(bool other) { if (other) seed = Rng.Mix(seed, 77); double want = 1.8 * Math.Pow(5, km.Value); var s = Lines.Dice(seed, want, curvy.Value); if (s == null) return; now = s; var l = new Lap(s); kmText.Text = Ui.Km(l.Length); var p = new List<Point>(); int n = 400; for (int i = 0; i < n; i++) { double x, y, a, b, k; l.At(l.Length * i / n, out x, out y, out a, out b, out k); p.Add(new Point(x, -y)); } paper.Points(p, true, l.Line / l.Length); }
        public DiceBox With(uint s) { seed = s; Roll(false); return this; }
        public void Show() { sh.Show(card, null); }
    }

    // Into the game's own list of tracks: as a new one, or over one that is there.
    class SaveBox
    {
        readonly Shell sh; readonly Card card; List<GameFolder> folders; GameFolder f; int slot = -1; string over = ""; bool saving; readonly WrapPanel places = new WrapPanel { Margin = new Thickness(-6, 0, -6, 0) }; readonly Border name; readonly TextBlock note; readonly Btn save;
        public SaveBox(Shell s)
        {
            sh = s; folders = GameStore.Folders(); card = sh.Box(S.Get("sg.title"), 820); var top = new Grid(); top.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(220) }); top.ColumnDefinitions.Add(new ColumnDefinition()); card.In.Children.Add(top); top.Children.Add(new Sheet { Plain = true, Focusable = false, Cursor = Cursors.Arrow, Height = 140 }.Road(sh.D.R)); var r = new StackPanel { Margin = new Thickness(20, 0, 0, 0), VerticalAlignment = VerticalAlignment.Center }; Grid.SetColumn(r, 1); top.Children.Add(r); r.Children.Add(Ui.Bold(S.Get("ed.name"), 13, Ui.Dim)); name = Shell.Field(sh.D.P.Title == "" ? S.Get("app.untitled") : sh.D.P.Title, 40); name.Margin = new Thickness(0, 6, 0, 12); r.Children.Add(name);
            if (folders.Count > 1) { var words = new string[folders.Count]; for (int i = 0; i < words.Length; i++) words[i] = folders[i].Label; var p = new Pick(null, words, Kind.Quiet) { HorizontalAlignment = HorizontalAlignment.Left }; p.Chosen += delegate(int i) { f = folders[i]; List(); }; p.At = 0; r.Children.Add(p); }
            var h = Ui.Title(S.Get("sg.where"), 22, Ui.White); h.Margin = new Thickness(0, 18, 0, 8); card.In.Children.Add(h); card.In.Children.Add(new ScrollViewer { Content = places, MaxHeight = Math.Max(158, Math.Min(330, sh.ActualHeight - 404)), VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false }); note = Ui.Label("", 13, Ui.Dim); note.TextWrapping = TextWrapping.Wrap; note.Margin = new Thickness(0, 10, 0, 0); card.In.Children.Add(note); save = new Btn("save", S.Get("btn.save"), Kind.Red); save.Click += Go; card.In.Children.Add(Shell.Foot(save)); if (folders.Count > 0) f = folders[0]; List();
        }
        void List()
        {
            places.Children.Clear(); slot = -1; over = ""; var l = new List<Sheet>(); if (f == null) { note.Text = S.Get(GameStore.Gt5Dir == null ? "og.nogame" : "og.nosave.long"); save.IsEnabled = false; return; }
            Action<Sheet, int, string> pick = delegate(Sheet x, int n, string title) { foreach (var o in l) { o.On = o == x; o.InvalidateVisual(); } slot = n; over = title; note.Text = title == "" ? "" : S.Get("sg.backup2"); save.IsEnabled = n >= 0; }; Sheet first = null; if (CourseHelper.Available) { var a = new Sheet { Width = 180, Height = 146, Margin = new Thickness(6, 0, 6, 10), Sign = "+" }.Say(S.Get("sg.new"), ""); int free = GameStore.FreeSlot(f); a.Click += delegate { pick(a, free, ""); }; l.Add(a); first = a; }
            string mine = sh.D.P.Origin; foreach (var t in GameStore.Tracks(f)) { var q = t; var x = new Sheet { Width = 180, Height = 146, Margin = new Thickness(6, 0, 6, 10) }; try { x.Road(PwyFormat.Read(t.Pwy).Road); } catch { } x.Say(t.Title == "" ? t.Name : t.Title, ""); x.Click += delegate { pick(x, q.Slot, q.Title == "" ? q.Name : q.Title); }; l.Add(x); if (mine == f.TitleId + "/" + t.Name) first = x; } foreach (var x in l) places.Children.Add(x); save.IsEnabled = false; if (first == null) { note.Text = S.Get("sg.nohelper.short"); return; } if (first == l[0] && CourseHelper.Available) pick(first, GameStore.FreeSlot(f), ""); else foreach (var t in GameStore.Tracks(f)) if (mine == f.TitleId + "/" + t.Name) pick(first, t.Slot, t.Title == "" ? t.Name : t.Title);
        }
        public void Show() { sh.Show(card, delegate { if (!saving) sh.Close(); }); }
        void Go()
        {
            if (saving) return; if (GameStore.GameRunning()) { note.Text = S.Get("sg.running"); return; } string title = ((TextBox)name.Child).Text.Trim(); if (title == "") title = S.Get("app.untitled"); sh.D.Set(delegate(TrackProject p) { p.Title = title; }, null); saving = sh.Saving = true; save.IsEnabled = places.IsEnabled = false; note.Text = S.Get("sg.saving"); int to = slot; string was = over; var folder = f; var doc = sh.D; var project = doc.P;
            Action work = delegate
            {
                string said = null, origin = null; bool ok = false; try
                {
                    var p = GameSave.ForGame(project, folder); if (was != "") { int listed; string backups; GameSave.Replace(p, folder, to, out listed, out backups); ok = true; if (listed != 1) said = S.Get(listed == 0 ? "sg.notlisted" : "sg.oldname"); origin = folder.TitleId + "/course" + to.ToString("0000"); } else { int n = GameSave.AddNew(p, folder, out said); ok = n > 0; if (ok) { said = null; origin = folder.TitleId + "/course" + n.ToString("0000"); } }
                }
                catch (Exception e) { said = Shell.Plain(e); }
                Action done = delegate { saving = sh.Saving = false; if (ok) { if (ReferenceEquals(doc.P, project)) { doc.P.Origin = origin; doc.Version++; } sh.Close(); sh.Say(said ?? string.Format(S.Get("sg.done2"), title)); } else { save.IsEnabled = places.IsEnabled = true; note.Text = said ?? ""; } sh.Saved(ok); }; if (Program.Pictures) done(); else sh.Dispatcher.BeginInvoke(done);
            }; if (Program.Pictures) work(); else new Thread(delegate() { work(); }) { IsBackground = true }.Start();
        }
    }
}
