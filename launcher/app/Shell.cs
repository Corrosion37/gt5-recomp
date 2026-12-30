// The inside of the launcher's window: title line with the tabs, the page, its foot with PLAY (Strip.cs), and what opens over
// a page (lists, questions, small menus). It also moves between the stops for the arrow keys and the controller.
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Effects;
using System.Windows.Threading;

namespace Gt5Launcher
{
    // A page of a tab.
    abstract class Page : Grid
    {
        public Shell Shell;
        public Hub A { get { return Shell.A; } }
        public virtual void Shown() { }              // each time the tab comes up
        public virtual void Hidden() { }
        public virtual void Refresh() { }            // the settings file changed, a helper ended, the language changed
        public virtual bool Back() { return false; } // the page's own way back (from a row to the list at the left)
        public virtual Stop First() { var l = new List<Stop>(); Ui.Stops(this, l); return l.Count > 0 ? l[0] : null; }
    }

    // Something over the page. Ends with Escape, B or a click beside it.
    class Layer
    {
        public Grid Root;
        public FrameworkElement Box;
        public ModCard Card;                         // the mod whose window it is
        public Stop Was;                             // where the focus goes back to
        public Action Closed;
        public bool Stays;                           // only its own buttons close it
        public Func<bool> Back;                      // its own way back, before it closes
        public Func<Key, bool, bool, bool> Keys;     // keys of its own (the key, Ctrl, Shift), while nothing is being typed
    }

    class Shell : Grid
    {
        public readonly Hub A;
        public readonly Grid Title = new Grid(), Body = new Grid(), Over = new Grid(), Backdrop = new Grid();
        public readonly StackPanel Tabs = new StackPanel { Orientation = Orientation.Horizontal };
        public readonly StackPanel Ends = new StackPanel { Orientation = Orientation.Horizontal };
        readonly Dictionary<string, Page> pages = new Dictionary<string, Page>();
        readonly List<Tab> tabs = new List<Tab>();
        readonly List<Layer> layers = new List<Layer>();
        public string At = "";
        Stop cur;
        public bool ByKeys;                          // the keyboard or the controller was used last: the current stop is drawn
        public Action Quit = delegate { }, Small = delegate { };
        public IconBtn HelpBtn;
        public readonly Foot Foot;
        readonly Border toast; readonly TextBlock toastText; DispatcherTimer toastEnd;
        TextBlock word5;

        public Shell(Hub a)
        {
            A = a; Background = Ui.Bg; ClipToBounds = true; UseLayoutRounding = true; SnapsToDevicePixels = true;
            TextElement2.SetFont(this, Ui.Font);
            TextOptions.SetTextFormattingMode(this, TextFormattingMode.Ideal);
            Children.Add(Backdrop);
            Children.Add(Body);
            Title.Height = 60; Title.Background = Ui.Foot; Title.VerticalAlignment = VerticalAlignment.Top; Children.Add(Title);
            Foot = new Foot(this); Children.Add(Foot);
            Children.Add(Over);
            var logo = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center, IsHitTestVisible = false, Margin = new Thickness(44, 0, 26, 0) };
            logo.Children.Add(Ui.Big("GRAN TURISMO", 21, Ui.Text));
            word5 = Ui.Big("5", 18, Paper.Ink); word5.HorizontalAlignment = HorizontalAlignment.Center;
            logo.Children.Add(new Border { Width = 25, Height = 25, CornerRadius = new CornerRadius(12.5), Background = Paper.Cream, Margin = new Thickness(8, 0, 0, 0), Child = word5 });      // a start number
            var left = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Left };
            Tabs.VerticalAlignment = VerticalAlignment.Center;
            left.Children.Add(logo); left.Children.Add(Tabs); Title.Children.Add(left);
            toastText = Ui.Label("", 14, Ui.Text); toastText.TextWrapping = TextWrapping.Wrap; toastText.TextAlignment = TextAlignment.Center;
            toast = new Border { Background = Ui.Hot, CornerRadius = new CornerRadius(8), Padding = new Thickness(18, 10, 18, 11), MaxWidth = 620, HorizontalAlignment = HorizontalAlignment.Center,
                                 VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(0, 0, 0, Foot.High + 4), Child = toastText, Visibility = Visibility.Collapsed, IsHitTestVisible = false };
            Children.Add(toast);
            Ends.HorizontalAlignment = HorizontalAlignment.Right; Ends.VerticalAlignment = VerticalAlignment.Center; Ends.Margin = new Thickness(0, 0, 20, 0);
            Title.Children.Add(Ends);
        }

        // -- tabs and pages --
        static readonly string[] Names = { "play", "settings", "mods", "save", "online" };
        static Page Make(string id)
        {
            switch (id)
            {
                case "play": return new PagePlay();
                case "settings": return new PageSettings();
                case "mods": return new PageMods();
                case "save": return new PageSave();
                default: return new PageOnline();
            }
        }
        // All of it in the language of now, on the page it was on.
        public void Rebuild()
        {
            string at = At, part = "";
            var set = PageOf("settings") as PageSettings; if (set != null) part = set.Part;
            while (layers.Count > 0) { var l = layers[layers.Count - 1]; layers.Remove(l); Over.Children.Remove(l.Root); }
            At = "";
            Build();
            set = PageOf("settings") as PageSettings; if (set != null && part != "") set.Part = part;
            Go(at == "" ? "play" : at);
        }
        public void Build()
        {
            Tabs.Children.Clear(); tabs.Clear(); pages.Clear(); Body.Children.Clear(); Backdrop.Children.Clear(); Ends.Children.Clear(); cur = null;
            foreach (string n in Names)
            {
                string id = n;
                var t = new Tab(id, T.Get("tab." + id), false);
                t.Click += delegate { Go(id); };
                tabs.Add(t); Tabs.Children.Add(t);
                var p = Make(id); p.Shell = this; pages[id] = p;
            }
            Foot.Refresh();
            HelpBtn = new IconBtn("M5.6,6 A2.4,2.4 0 1 1 8.9,8.3 C8.2,8.6 8,9 8,9.8 M8,12.3 L8,12.31", "?", 40, delegate { HelpMenu.Open(this); }) { Paper = Gt5Launcher.Paper.Cream };
            Ends.Children.Add(HelpBtn);
            var min = new IconBtn(Ui.Min, T.Get("w.small"), 40, delegate { Small(); }) { Paper = Gt5Launcher.Paper.Cream }; Ends.Children.Add(min);
            var x = new IconBtn(Ui.Cross, T.Get("w.close"), 40, delegate { Quit(); }) { Paper = Gt5Launcher.Paper.Cream, HotBack = Ui.Veil2 }; Ends.Children.Add(x);
        }
        public Page PageOf(string id) { Page p; return pages.TryGetValue(id, out p) ? p : null; }
        public Page Now { get { return PageOf(At); } }

        public void Go(string id)
        {
            Page to = PageOf(id);
            if (to == null) return;
            CloseAll();
            if (At != id)
            {
                Page from = Now;
                if (from != null) from.Hidden();
                At = id;
                Body.Children.Clear(); Backdrop.Children.Clear();
                foreach (var t in tabs) t.Selected = t.Id == id;
                Body.Children.Add(to);
                bool play = id == "play"; Body.Margin = new Thickness(0, 60, 0, play ? 0 : Foot.High); Foot.Clear = play; Title.Background = play ? Ui.Glass : Ui.Foot;       // (its picture goes to the bottom)
                to.Shown(); Foot.Refresh();
                if (!Ui.Still) { to.Opacity = 0; Ui.Fade(to, 1, 160); }
            }
            Settle();
            Put(to.First(), ByKeys);
        }
        public void RefreshAll() { foreach (var p in pages.Values) p.Refresh(); Foot.Refresh(); if (cur != null && !Holds(Top, cur)) Put(null, false); }

        // Everything in its place now (a page just built has no sizes yet).
        public void Settle()
        {
            if (ActualWidth <= 0) return;
            UpdateLayout();
        }

        public void Say(string line)
        {
            if (string.IsNullOrEmpty(line)) return;
            toastText.Text = line; toast.Visibility = Visibility.Visible;
            if (Ui.Still) return;
            toast.Opacity = 0; Ui.Fade(toast, 1, 120);
            if (toastEnd == null) { toastEnd = new DispatcherTimer(); toastEnd.Tick += delegate { toastEnd.Stop(); Ui.Fade(toast, 0, 200); A.After(260, delegate { if (!toastEnd.IsEnabled) Unsay(); }); }; }
            toastEnd.Stop(); toastEnd.Interval = TimeSpan.FromMilliseconds(2200 + 45 * line.Length); toastEnd.Start();
        }
        public string Said { get { return toast.Visibility == Visibility.Visible ? toastText.Text : ""; } }
        public void Unsay() { toast.Visibility = Visibility.Collapsed; }

        // -- the current stop --
        public Stop Current { get { return cur; } }
        Visual Top { get { return layers.Count > 0 ? (Visual)layers[layers.Count - 1].Root : this; } }
        static bool Holds(Visual root, Visual v) { return v != null && (v == root || root.IsAncestorOf(v)); }

        public void Put(Stop s, bool draw)
        {
            if (cur != null && cur != s) cur.Mark(false);
            cur = s;
            ByKeys = draw;
            if (s == null) return;
            s.Mark(draw);
            var f = Keyboard.FocusedElement as DependencyObject;
            if (PresentationSource.FromVisual(s) != null && !(f is TextBox && Holds(s, (Visual)f))) s.Focus();
            if (draw) { var sc = Ui.Above<Scroll>(s); if (sc == null) { var of = Ui.Above<Side>(s); if (of != null) of.ToTop(); } while (sc != null) { sc.Show(s); sc = Ui.Above<Scroll>(VisualTreeHelper.GetParent(sc)); } }
        }
        // Set while a key for the game is being picked: it gets every key first, by the name the game has for it (null: one it hasn't).
        public Action<string> Taker;
        public void TakeMouse(string button) { var t = Taker; if (t != null) t(button); }

        Key took;                                     // the key just taken: held down it says nothing more
        // held: the key repeats. True: that press is dealt with.
        public bool Held(Key k, bool held) { if (held && k == took) return true; took = Key.None; return false; }
        // One key of the keyboard. box: the line that is being typed in. True: it is dealt with.
        public bool Press(Key k, ModifierKeys mod, TextBox box)
        {
            bool ctrl = (mod & ModifierKeys.Control) != 0, shift = (mod & ModifierKeys.Shift) != 0;
            if (Taker != null) { took = k; Taker(k == Key.Escape ? "Esc" : KeyBinds.FromKey(KeyInterop.VirtualKeyFromKey(k), k == Key.RightShift ? 0x360000 : k == Key.RightCtrl || k == Key.RightAlt ? 0x01000000 : 0)); return true; }
            var own = box == null && layers.Count > 0 ? layers[layers.Count - 1].Keys : null;
            if (own != null && own(k, ctrl, shift)) return true;
            // A long list where several lines can be selected has keys of its own.
            var list = box == null && (ctrl || shift) ? cur as BigList : null;
            if (list != null && Holds(Top, list) && list.Press(k, ctrl, shift)) { Put(list, true); return true; }
            NavKey n;
            switch (k)
            {
                case Key.Up: n = NavKey.Up; break;
                case Key.Down: n = NavKey.Down; break;
                case Key.Left: if (box != null) return false; n = NavKey.Left; break;
                case Key.Right: if (box != null) return false; n = NavKey.Right; break;
                case Key.Enter: n = NavKey.Ok; break;
                case Key.Space: if (box != null) return false; n = NavKey.Ok; break;
                case Key.Escape: n = NavKey.Back; break;
                case Key.Delete: if (box != null) return false; n = NavKey.Undo; break;
                case Key.Tab: if (ctrl) { Do(shift ? NavKey.Prev : NavKey.Next); return true; } if (box != null) End(box, false); return Along(!shift);
                case Key.PageDown: if (!ctrl) return false; n = NavKey.Next; break;
                case Key.PageUp: if (!ctrl) return false; n = NavKey.Prev; break;
                case Key.F: if (!ctrl) return false; Find(); return true;
                default: return false;
            }
            // Leaving a line that was typed in: its text counts, and the arrows go on from it.
            if (box != null && n != NavKey.Ok && End(box, n == NavKey.Back)) return true;
            return Do(n) || n != NavKey.Ok;
        }
        bool End(TextBox box, bool stay)
        {
            var f = Ui.Above<Field>(box);
            if (f == null) return false;
            f.Finish();
            if (stay) FocusOn(f);
            return stay;
        }
        // Tab and Shift+Tab: the next stop in the order of the page.
        public bool Along(bool on)
        {
            var l = All();
            if (l.Count == 0) return false;
            int i = cur == null ? -1 : l.IndexOf(cur);
            Put(l[i < 0 ? 0 : (i + (on ? 1 : l.Count - 1)) % l.Count], true);
            return true;
        }
        public void Find() { Go("settings"); var p = PageOf("settings") as PageSettings; if (p != null) p.Find(); }
        public void FocusOn(Stop s) { Keyboard.ClearFocus(); s.Focus(); Put(s, ByKeys); }
        public void MouseTakesOver() { if (ByKeys) { ByKeys = false; if (cur != null) cur.Mark(false); } }

        public List<Stop> All()
        {
            var l = new List<Stop>();
            if (layers.Count > 0) Ui.Stops(layers[layers.Count - 1].Root, l);
            else { Ui.Stops(Title, l); Ui.Stops(Body, l); Ui.Stops(Foot, l); }
            return l;
        }

        // One key or button. True when it did something.
        public bool Do(NavKey k)
        {
            if (Taker != null) { if (k == NavKey.Back) Taker("Esc"); return true; }      // the controller, while a key is waited for
            Settle();
            if (cur != null && (!Holds(Top, cur) || !Ui2.Shown(cur, this))) cur = null;
            if (k == NavKey.Back) { return GoBack(); }
            if (layers.Count == 0 && (k == NavKey.Prev || k == NavKey.Next)) { Step(k == NavKey.Next ? 1 : -1); return true; }
            if (layers.Count == 0 && k == NavKey.Start) { A.Game.Play(); return true; }
            if (cur == null || !cur.Marked)
            {
                // The first press shows where one is; Ok already counts.
                if (cur == null) { var p = Now; Put(layers.Count == 0 && p != null ? p.First() : FirstOf(All()), true); }
                else Put(cur, true);
                if (k != NavKey.Ok && !(cur is Tab)) return true;
            }
            if (cur == null) return false;
            if (cur.On(k)) return true;
            if (cur is Tab && tabs.Contains((Tab)cur) && k == NavKey.Down) { var p = Now; var f = p == null ? null : p.First(); if (f != null) { Put(f, true); return true; } }
            Stop to = Near(cur, k);
            if (to != null) Put(to, true);
            return to != null;
        }
        static Stop FirstOf(List<Stop> l) { return l.Count > 0 ? l[0] : null; }
        // A window's content came later than the window: to its first stop, unless something is open over it.
        public void PutFirst(FrameworkElement place)
        {
            if (!Holds(Top, place)) return;
            var l = new List<Stop>(); Ui.Stops(place, l); if (l.Count > 0) Put(l[0], ByKeys);
        }

        public void Step(int d)
        {
            int i = tabs.FindIndex(delegate (Tab t) { return t.Id == At; });
            if (i < 0) return;
            ByKeys = true;
            Go(tabs[(i + d + tabs.Count) % tabs.Count].Id);
        }

        bool GoBack()
        {
            if (layers.Count > 0) { var l = layers[layers.Count - 1]; if (l.Back != null && l.Back()) return true; if (!l.Stays) Close(l); return true; }
            var p = Now;
            if (p != null && p.Back()) return true;
            var t = tabs.Find(delegate (Tab x) { return x.Id == At; });
            if (cur == t) return false;
            Put(t, true);
            return true;
        }

        // The nearest stop in a direction: what lies straight ahead first, then what is a little to the side.
        public Stop Near(Stop from, NavKey k)
        {
            Rect a = Ui.Where(from, this);
            Stop best = null; double low = double.MaxValue;
            bool page = At != "play" && !Holds(Foot, from);
            foreach (var s in All())
            {
                if (s == from) continue;
                Rect b = Ui.Where(s, this);
                if (b.IsEmpty) continue;
                double ahead, aside;
                // From a page to its foot only down, and only where the page has nothing more (the end of a long list lies lower than the window).
                if (page && Holds(Foot, s)) { if (k == NavKey.Down && best == null) best = s; continue; }
                if (k == NavKey.Up || k == NavKey.Down)
                {
                    ahead = k == NavKey.Down ? b.Top - a.Bottom : a.Top - b.Bottom;
                    if ((k == NavKey.Down ? b.Top + b.Height / 2 <= a.Top + a.Height / 2 + 2 : b.Top + b.Height / 2 >= a.Top + a.Height / 2 - 2) || ahead < -6) continue;
                    aside = Math.Max(0, Math.Max(b.Left - a.Right, a.Left - b.Right));
                }
                else
                {
                    ahead = k == NavKey.Right ? b.Left - a.Right : a.Left - b.Right;
                    if (ahead < -6) continue;
                    aside = Math.Max(0, Math.Max(b.Top - a.Bottom, a.Top - b.Bottom));
                    if (aside > 0) aside += 40;
                }
                double off = k == NavKey.Up || k == NavKey.Down ? Math.Abs(b.Left - a.Left) * 0.01 : Math.Abs(b.Top + b.Height / 2 - a.Top - a.Height / 2) * 0.3;
                double sum = Math.Max(0, ahead) + aside * 2 + off;
                if (sum < low) { low = sum; best = s; }
            }
            return best;
        }

        // -- what opens over the page --
        public Layer Open(FrameworkElement box, bool shade, bool stays, Action closed)
        {
            var l = new Layer { Box = box, Was = cur, Closed = closed, Stays = stays, Root = new Grid() };
            var back = new Border { Background = shade ? Ui.Shade : Ui.None };
            back.MouseLeftButtonDown += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; if (!l.Stays) Close(l); };
            l.Root.Children.Add(back); l.Root.Children.Add(box);
            layers.Add(l); Over.Children.Add(l.Root);
            if (cur != null) cur.Mark(false);
            cur = null;
            if (!Ui.Still)
            {
                l.Root.Opacity = 0; Ui.Fade(l.Root, 1, 110);
                if (shade)
                {
                    var tr = new TranslateTransform(0, 10); box.RenderTransform = tr;
                    tr.BeginAnimation(TranslateTransform.YProperty, new DoubleAnimation(0, TimeSpan.FromMilliseconds(160)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } });
                }
            }
            Settle();
            return l;
        }
        public void Close(Layer l)
        {
            if (!layers.Contains(l)) return;
            var box = Keyboard.FocusedElement as TextBox; if (box != null && Holds(l.Root, box)) End(box, false);     // what was typed counts
            layers.Remove(l);
            Over.Children.Remove(l.Root);
            Put(l.Was != null && Holds(Top, l.Was) ? l.Was : null, ByKeys);
            if (l.Closed != null) l.Closed();
        }
        public Layer Last { get { return layers.Count == 0 ? null : layers[layers.Count - 1]; } }
        public void CloseAll() { while (layers.Count > 0) Close(layers[layers.Count - 1]); }
        public int Layers { get { return layers.Count; } }
        // Nothing is open over the page and nothing is being typed.
        public bool Resting { get { return layers.Count == 0 && Taker == null && !(Keyboard.FocusedElement is TextBox); } }
        public Layer TopLayer { get { return layers.Count > 0 ? layers[layers.Count - 1] : null; } }

        static Border Sheet(UIElement child, double radius)
        {
            return new Border { Background = Ui.Card, CornerRadius = new CornerRadius(radius), BorderBrush = Ui.Hot, BorderThickness = new Thickness(1), Child = child, SnapsToDevicePixels = true,
                                Effect = new DropShadowEffect { BlurRadius = 28, ShadowDepth = 6, Direction = 270, Opacity = 0.55, Color = Colors.Black } };
        }

        // A list below (or above) the value it belongs to.
        public void OpenList(FrameworkElement by, string[] names, int chosen, Action<int> pick)
        {
            Settle();
            Rect r = Ui.Where(by, this);
            var p = new StackPanel { Margin = new Thickness(4) };
            Layer l = null; Item on = null;
            for (int i = 0; i < names.Length; i++)
            {
                int k = i;
                var it = new Item(names[i], i == chosen);
                it.Click += delegate { Close(l); pick(k); };
                p.Children.Add(it);
                if (i == chosen) on = it;
            }
            double all = names.Length * 36 + 10, below = ActualHeight - r.Bottom - 16, above = r.Top - 16;
            bool up = below < Math.Min(all, 190) && above > below;
            double h = Math.Min(all, Math.Min(up ? above : below, 372));
            var sc = new Scroll(p);
            var box = Sheet(sc, 8);
            box.Width = Math.Max(r.Width, 200); box.Height = h; box.HorizontalAlignment = HorizontalAlignment.Left; box.VerticalAlignment = VerticalAlignment.Top;
            box.Margin = new Thickness(Math.Min(r.Left, ActualWidth - box.Width - 12), up ? r.Top - h - 4 : r.Bottom + 4, 0, 0);
            bool keys = ByKeys;
            l = Open(box, false, false, null);
            if (on != null) sc.Show(on);
            Put(on ?? FirstOf(All()), keys);
        }

        // A small menu: words, each does something. A null name is a line between.
        public void OpenMenu(Rect at, double width, IList<Entry> items)
        {
            var p = new StackPanel { Margin = new Thickness(6) };
            Layer l = null;
            foreach (var x in items)
            {
                if (x == null) { p.Children.Add(new Border { Height = 1, Background = Ui.Hot, Margin = new Thickness(8, 6, 8, 6) }); continue; }
                Entry e = x;
                var it = new Item(e.Name, false, e.Right);
                it.Click += delegate { if (e.Flip != null) { e.Flip(); it.Right(e.Right != null ? e.Right() : null); return; } Close(l); e.Do(); };
                p.Children.Add(it);
            }
            var box = Sheet(p, 8);
            box.Width = width; box.HorizontalAlignment = HorizontalAlignment.Left; box.VerticalAlignment = VerticalAlignment.Top;
            box.Margin = new Thickness(Math.Max(8, Math.Min(at.Left, ActualWidth - width - 12)), at.Bottom + 4, 0, 0);
            bool keys = ByKeys;
            l = Open(box, false, false, null);
            if (box.ActualHeight > 0 && at.Bottom + 4 + box.ActualHeight > ActualHeight - 8) box.Margin = new Thickness(box.Margin.Left, Math.Max(8, at.Top - 4 - box.ActualHeight), 0, 0);
            if (keys) Put(FirstOf(All()), true);
        }

        // A question or a note: a title, a sentence at most, one or two words to answer with.
        public Layer Ask(string title, string text, string yes, string no, Action onYes, Action onNo) { return Ask(title, text, yes, no, onYes, onNo, null, null); }
        // more: a word at the left that opens something and leaves the question there (a licence).
        public Layer Ask(string title, string text, string yes, string no, Action onYes, Action onNo, string more, Action onMore)
        {
            var p = new StackPanel { Margin = new Thickness(28, 24, 28, 24) };
            var h = Ui.Bold(title, 18, Ui.Text); h.TextWrapping = TextWrapping.Wrap; h.TextTrimming = TextTrimming.None; p.Children.Add(h);
            if (!string.IsNullOrEmpty(text))
            {
                var t = Ui.Label(text, 14, Ui.Dim); t.TextWrapping = TextWrapping.Wrap; t.TextTrimming = TextTrimming.None; t.LineHeight = 21; t.Margin = new Thickness(0, 12, 0, 0); p.Children.Add(t);
            }
            var b = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 24, 0, 0) };
            Layer l = null; bool said = false;
            if (no != null) b.Children.Add(new Btn(no, Look2.Text, delegate { said = true; Close(l); if (onNo != null) onNo(); }) { Height = 36, Margin = new Thickness(0, 0, 8, 0) });
            var y = new Btn(yes, onYes != null && no != null ? Look2.Main : Look2.Plain, delegate { said = true; Close(l); if (onYes != null) onYes(); }) { Height = 36 };
            b.Children.Add(y);
            var line = new Grid(); line.Children.Add(b);
            if (more != null) line.Children.Add(new Btn(more, Look2.Text, onMore) { Height = 36, HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(-8, 24, 0, 0) });
            p.Children.Add(line);
            var box = Sheet(p, 10); box.Background = Ui.Bg; box.Width = 440; box.HorizontalAlignment = HorizontalAlignment.Center; box.VerticalAlignment = VerticalAlignment.Center;
            l = Open(box, true, false, delegate { if (!said && onNo != null) onNo(); });
            Put(y, true);
            return l;
        }
        public Layer Note(string title, string text) { return Ask(title, text, T.Get("ok"), null, null, null); }

        // A window inside the window: a title, a cross, and whatever it holds.
        // h below 0: as high as what is in it, up to that.
        public string Of = "";                          // whose window the next one is, where its title isn't the mod's name
        public Layer Sheet2(string title, FrameworkElement inside, double w, double h, Action closed)
        {
            // The title lies on paper: a mod's window has its page's colour and its print, the others a dark one.
            var g = new DockPanel(); var card = Of != "" ? Gallery.By(Of) : Gallery.Called(title); Of = "";
            if (card == null && layers.Count > 0) card = layers[layers.Count - 1].Card;                        // a window out of a mod's window
            string of = card != null ? card.Page : At == "settings" || At == "save" || At == "online" ? At : "browse"; var ink = Paper.On(of);
            var top = new Grid { Height = 64, Background = Paper.Sheet(of) }; DockPanel.SetDock(top, Dock.Top);
            Layer l = null;
            var its = Ui.Big(title, 31, ink); its.Margin = new Thickness(28, 0, card == null ? 64 : 190, 2); top.Children.Add(its);
            if (card != null) top.Children.Add(new Print(card.Id, 94, 4, 3.5, this) { HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 76, 0) });
            top.Children.Add(new IconBtn(Ui.Cross, T.Get("w.close"), 38, delegate { Close(l); }) { Paper = ink, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 0, 14, 0) });
            g.Children.Add(top); g.Children.Add(new Border { Padding = new Thickness(28, 18, 28, 22), Child = inside });
            g.SizeChanged += delegate { g.Clip = new RectangleGeometry(new Rect(0, 0, g.ActualWidth, g.ActualHeight), 9, 9); };
            var box = Sheet(g, 10); box.Background = Ui.Bg; box.BorderThickness = new Thickness(0); box.MaxWidth = w; box.MaxHeight = Math.Abs(h) + 12; box.Margin = new Thickness(36, 24, 36, 24);
            box.HorizontalAlignment = HorizontalAlignment.Stretch; box.VerticalAlignment = h < 0 ? VerticalAlignment.Center : VerticalAlignment.Stretch;
            bool keys = ByKeys;
            l = Open(box, true, false, closed); l.Card = card;
            var stops = new List<Stop>(); Ui.Stops(inside, stops);
            Put(FirstOf(stops) ?? FirstOf(All()), keys);
            return l;
        }
        // One without a line of its own: what is in it goes up to the edges (a mod's sheet with its printed head).
        public Layer Sheet3(string title, FrameworkElement inside, Brush ink, double w, double h, Action closed)
        {
            var g = new Grid(); Layer l = null; g.Children.Add(inside);
            g.Children.Add(new IconBtn(Ui.Cross, T.Get("w.close"), 38, delegate { Close(l); }) { Paper = ink, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, 12, 12, 0) });
            g.SizeChanged += delegate { g.Clip = new RectangleGeometry(new Rect(0, 0, g.ActualWidth, g.ActualHeight), 9, 9); };
            var box = Sheet(g, 10); box.Background = Ui.Bg; box.BorderThickness = new Thickness(0); box.MaxWidth = w; box.MaxHeight = h; box.Margin = new Thickness(36, 28, 36, 28);
            box.HorizontalAlignment = HorizontalAlignment.Stretch; box.VerticalAlignment = VerticalAlignment.Center; AutomationProperties.SetName(box, title);
            bool keys = ByKeys; l = Open(box, true, false, closed);
            var stops = new List<Stop>(); Ui.Stops(inside, stops); Put(FirstOf(stops) ?? FirstOf(All()), keys);
            return l;
        }
    }

    class Entry
    {
        public string Name; public Action Do, Flip; public Func<string> Right;
        public Entry(string n, Action a) { Name = n; Do = a; }
        public Entry(string n, Action flip, Func<string> right) { Name = n; Flip = flip; Right = right; }
    }

    // A line of an open list or menu.
    class Item : Stop
    {
        readonly TextBlock text, right;
        readonly bool on;
        public Item(string s, bool chosen) : this(s, chosen, null) { }
        public Item(string s, bool chosen, Func<string> r)
        {
            Say = s; on = chosen; Height = 36; Padding = new Thickness(10, 0, 10, 1); Cursor = Cursors.Hand; CornerRadius = new CornerRadius(5);
            var d = new DockPanel();
            if (r != null) { right = Ui.Label(r(), 13, Ui.Dim); DockPanel.SetDock(right, Dock.Right); d.Children.Add(right); }
            text = Ui.Label(s, 14, Ui.Text); if (chosen) text.FontWeight = FontWeights.SemiBold;
            if (chosen) { var t = Ui.Icon(Ui.Tick, Ui.Red, 1.8); DockPanel.SetDock(t, Dock.Right); d.Children.Add(t); }
            d.Children.Add(text); Child = d;
        }
        public void Right(string s) { if (right != null) right.Text = s ?? ""; }
        protected override void Look() { base.Look(); Background = over || mark ? Ui.Hot : Ui.None; }
        protected override System.Windows.Automation.Peers.AutomationControlType Kind { get { return System.Windows.Automation.Peers.AutomationControlType.MenuItem; } }
    }

    static class Ui2
    {
        public static bool Shown(DependencyObject d, DependencyObject root)
        {
            while (d != null && d != root) { var u = d as UIElement; if (u != null && (u.Visibility != Visibility.Visible || !u.IsEnabled)) return false; d = VisualTreeHelper.GetParent(d); }
            return d == root;
        }
    }
    static class TextElement2
    {
        public static void SetFont(DependencyObject d, FontFamily f) { System.Windows.Documents.TextElement.SetFontFamily(d, f); }
    }
}
