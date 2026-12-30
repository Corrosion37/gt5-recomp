// --screenshot <folder> click: the whole launcher used by itself, without a window anybody could see. The Shell stands in a window that is
// only there for messages; the mouse's and the keyboard's events are raised in the program. Every tab is opened, every value changed and
// changed back, by mouse and by keys, and settings.bat has to be the same afterwards. What went wrong is written to clicks.txt.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    static class Clicks
    {
        static Hub A; static Shell S;
        static readonly StringBuilder log = new StringBuilder();
        static int bad, changed, clicked;
        static void Bad(string s) { bad++; log.Append("WRONG  ").Append(s).Append("\r\n"); }
        static void Said(string s) { log.Append("       ").Append(s).Append("\r\n"); }

        public static int Run(string dir)
        {
            var p = new Paths();
            string file = p.Settings, was = File.Exists(file) ? File.ReadAllText(file) : null;
            string own = Path.Combine(p.Gt5, "scratch", "launcher_own.jpg"); byte[] ownWas = File.Exists(own) ? File.ReadAllBytes(own) : null;
            Outside.Test = delegate (string what, string which) { return what == "open" && which.Contains("*.png") ? Some(dir) : null; };      // no window of Windows' opens
            HwndSource src = null;
            try
            {
                // A file as players have them: lines of an older launcher, one of the player's own, a value nobody here offers.
                File.WriteAllText(file, "@echo off\r\nset \"LD_AA=\"\r\nset \"PS3_MONITOR=\"\r\nset \"GT5_LAUNCHER_REV=25\"\r\nset \"LD_RES_TARGET=\"\r\nset \"GT5_LAP_POST=1\"\r\nset \"MY_OWN=1\"\r\nREM mine\r\n");
                A = new Hub(p, true) { Writes = true };
                A.Save();
                string start = File.ReadAllText(file);
                if (start.IndexOf("MY_OWN=1", StringComparison.Ordinal) < 0 || start.IndexOf("REM mine", StringComparison.Ordinal) < 0) Bad("the player's own lines are gone:\r\n" + start);
                S = Shots.New(A);
                src = new HwndSource(new HwndSourceParameters("GT5 launcher test") { ParentWindow = new IntPtr(-3), WindowStyle = 0, Width = (int)MainWindow.W, Height = (int)MainWindow.H });     // HWND_MESSAGE
                src.RootVisual = S;
                Lay();
                foreach (string t in new[] { "settings", "mods", "save", "online", "play" })
                {
                    Tab tab = null;
                    foreach (var s in S.All()) if (s is Tab && ((Tab)s).Id == t) tab = (Tab)s;
                    if (tab == null) { Bad("no tab " + t); continue; }
                    Click(tab, "tab " + t); if (S.At != t) Bad("a click on the tab " + t + " leaves " + S.At);
                }
                Settings1(file, start);
                Reach();
                Windows1();
                Cards();
                Tabs();
                if (Same(File.ReadAllText(file)) != Same(start)) Bad("settings.bat isn't as before at the end:\r\n" + File.ReadAllText(file) + "it was:\r\n" + start);
            }
            catch (Exception e) { Bad(e.ToString()); }
            finally
            {
                try { if (src != null) src.Dispose(); } catch { }
                if (was == null) File.Delete(file); else File.WriteAllText(file, was);
                Outside.Test = null;
                if (ownWas != null) File.WriteAllBytes(own, ownWas); else File.Delete(own);
            }
            File.WriteAllText(Path.Combine(dir, "clicks.txt"), clicked + " clicks, " + changed + " values changed and changed back, " + bad + " wrong\r\n" + log, new UTF8Encoding(false));
            return bad == 0 ? 0 : 5;
        }
        static void Lay() { Shots.Lay(S); }

        // -- the mouse --
        // In the middle of an element. What lies over it there gets it, as with a real mouse: then it is said.
        static bool Click(FrameworkElement e, string what) { return Click(e, 0.5, what); }
        static bool Click(FrameworkElement e, double across, string what)
        {
            Lay();
            Rect r = Ui.Where(e, S);
            if (r.IsEmpty || r.Width < 1) { Bad(what + ": not on the page"); return false; }
            var at = new Point(r.Left + r.Width * across, r.Top + r.Height / 2);
            var hit = S.InputHitTest(at) as DependencyObject;
            var v = hit as Visual;
            if (v == null || !(v == e || e.IsAncestorOf(v))) { Bad(what + ": something else lies over it at " + at.X.ToString("0") + "," + at.Y.ToString("0") + " (" + (hit == null ? "nothing" : hit.GetType().Name) + ")"); return false; }
            clicked++;
            var u = (UIElement)hit;
            u.RaiseEvent(new MouseButtonEventArgs(Mouse.PrimaryDevice, Environment.TickCount, MouseButton.Left) { RoutedEvent = Mouse.MouseDownEvent, Source = u });
            u.RaiseEvent(new MouseButtonEventArgs(Mouse.PrimaryDevice, Environment.TickCount, MouseButton.Left) { RoutedEvent = Mouse.MouseUpEvent, Source = u });
            Shots.Pump();
            return true;
        }
        static List<T1> In<T1>(DependencyObject at) where T1 : class { var l = new List<T1>(); Shots.Collect(at, l); return l; }

        // A picture as a player could choose it.
        static string Some(string dir)
        {
            string f = Path.Combine(dir, "own.png");
            var px = new byte[4000 * 100 * 3]; for (int i = 0; i < px.Length; i++) px[i] = (byte)(i / 12000 * 2);
            var e = new PngBitmapEncoder(); e.Frames.Add(BitmapFrame.Create(BitmapSource.Create(4000, 100, 96, 96, PixelFormats.Bgr24, null, px, 12000)));
            using (var s = File.Create(f)) e.Save(s);
            return f;
        }

        // -- the settings --
        static Row RowOf(string id) { foreach (var r in In<Row>(S.Now)) if (r.Id == id) return r; return null; }
        static void Settings1(string file, string start)
        {
            S.Go("settings");
            var page = (PageSettings)S.Now;
            foreach (string part in new[] { "graphics", "controls", "game", "all" })
            {
                foreach (var t in In<Tab>(page)) if (t.Id == part) { Click(t, "part " + part); break; }
                if (page.Part != part) { Bad("a click on " + part + " leaves " + page.Part); page.Open(part); }
                Lay();
                var ids = new List<string>(); foreach (var r in In<Row>(page)) ids.Add(r.Id);
                if (part != "all" && ids.Count > 9) Bad(part + " has " + ids.Count + " rows");
                Said(part + ": " + ids.Count + " rows");
                foreach (string id in ids) One(id, part + " " + id, file, start);
            }
        }
        static void One(string id, string what, string file, string start)
        {
            var row = RowOf(id);
            if (row == null) { Bad(what + ": gone from the page"); return; }
            Lay(); var sc = Ui.Above<Scroll>(row); if (sc != null) sc.Show(row); Lay();
            var v = row.V;
            if (v is Fact || v is Buttons) return;
            if (v is FieldValue) { Types(id, what, file, start); return; }
            string first = v.Says;
            // 1. by mouse
            if (v is OnOff) Click(v, what);
            else if (v is Segments) { var s = (Segments)v; int n = s.Count, to = s.Chosen == 0 ? 1 : 0; Click(v, (to + 0.5) / n, what); }
            else if (v is Drop) { Click(v, what); Pick(what, first); }
            else if (v is Slide) { S.Put(row, true); S.Press(Key.Left, ModifierKeys.None, null); }
            Shots.Pump(); Lay();
            row = RowOf(id);
            if (row == null) { Bad(what + ": the row is gone after a change"); return; }
            string now = row.V.Says, after = File.ReadAllText(file);
            if (now == first) Bad(what + ": a click changes nothing (" + first + ")");
            if (after == start) Bad(what + ": settings.bat hasn't changed with " + first + " -> " + now);
            // 2. back, by keys
            S.Put(row, true);
            if (Turns(row.V)) S.Press(Key.Enter, ModifierKeys.None, null);
            else if (row.V is Slide) S.Press(Key.Right, ModifierKeys.None, null);
            else
                for (int i = 0; i < 60; i++)
                {
                    row = RowOf(id); if (row == null || row.V.Says == first) break;
                    var d = row.V as Drop; var g = row.V as Segments;
                    int at = d != null ? d.Chosen : g.Chosen, want = Array.IndexOf(d != null ? d.Names : g.Names, first);
                    S.Put(row, true);
                    S.Press(at > want ? Key.Left : Key.Right, ModifierKeys.None, null); Shots.Pump(); Lay();
                }
            Shots.Pump(); Lay();
            row = RowOf(id);
            if (row == null) { Bad(what + ": the row is gone after changing back"); return; }
            if (row.V.Says != first) Bad(what + ": " + now + " doesn't go back to " + first + " but to " + row.V.Says);
            string end = File.ReadAllText(file);
            if (end != start) { Bad(what + ": settings.bat differs after changing back:\r\n" + Differ(start, end)); A.S.Reload(); File.WriteAllText(file, start); A.S.Reload(); S.RefreshAll(); }
            changed++;
            // 3. another value once more, and the round arrow: by mouse, or by its key.
            row = RowOf(id);
            if (row == null || row.Changed) return;
            S.Put(row, true);
            NavKey go = Turns(v) ? NavKey.Ok : NavKey.Right;
            S.Do(go); Shots.Pump(); Lay(); row = RowOf(id);
            if (row != null && row.V.Says == first) { S.Put(row, true); S.Do(NavKey.Left); Shots.Pump(); Lay(); row = RowOf(id); }
            if (row == null) { Bad(what + ": the row is gone after another change"); return; }
            if (row.V.Says == first) { Bad(what + ": the keys don't change it"); return; }
            if (!row.Changed) Bad(what + ": no round arrow with " + row.V.Says);
            else if (arrows++ % 2 == 0) { Lay(); var sc2 = Ui.Above<Scroll>(row); if (sc2 != null) sc2.Show(row); Click(row.Arrow, what + " arrow"); }
            else { S.Put(row, true); S.Press(Key.Delete, ModifierKeys.None, null); }
            Shots.Pump(); Lay(); row = RowOf(id);
            if (row == null || row.Changed || row.V.Says != first) Bad(what + ": the round arrow doesn't bring back " + first + (row == null ? "" : " but " + row.V.Says));
            end = File.ReadAllText(file);
            if (end != start) { Bad(what + ": settings.bat differs after the round arrow:\r\n" + Differ(start, end)); A.S.Reload(); File.WriteAllText(file, start); A.S.Reload(); S.RefreshAll(); }
        }
        static bool Turns(Value v) { return v is OnOff || v is WithBtn; }      // (one with a button beside it while it is on)
        // A line to type in: written once it is left, and nothing left in the file when it is empty again.
        static void Types(string id, string what, string file, string start)
        {
            foreach (string t in new[] { "Marta", "" })
            {
                var row = RowOf(id); if (row == null) { Bad(what + ": gone from the page"); return; }
                var f = ((FieldValue)row.V).F; Click(f, what); f.Box.Text = t; f.Finish(); Shots.Pump(); Lay();
                string now = File.ReadAllText(file);
                if (t != "" && now.IndexOf("=" + t + "\"", StringComparison.Ordinal) < 0) Bad(what + ": settings.bat doesn't have " + t);
                if (t == "" && now != start) Bad(what + ": settings.bat differs after emptying it:\r\n" + Differ(start, now));
            }
            changed++;
        }
        static int arrows;
        // Another line of the open list.
        static void Pick(string what, string not)
        {
            if (S.Layers == 0) { Bad(what + ": the list doesn't open"); return; }
            foreach (var it in In<Item>(S.Over)) if (it.Say != not) { Click(it, what + " > " + it.Say); if (S.Layers != 0) Bad(what + ": the list stays open"); return; }
            Bad(what + ": nothing else in the list"); S.CloseAll();
        }
        static string Differ(string a, string b)
        {
            var x = new List<string>(a.Replace("\r", "").Split('\n')); var y = new List<string>(b.Replace("\r", "").Split('\n')); var s = "";
            foreach (string l in x) if (!y.Contains(l)) s += "         - " + l + "\r\n";
            foreach (string l in y) if (!x.Contains(l)) s += "         + " + l + "\r\n";
            return s;
        }

        // -- everything can be reached by keys alone: from the page's first stop on, with the arrows, Enter's place not needed --
        static void Reach()
        {
            foreach (string t in new[] { "first", "play", "settings", "mods", "save", "online" })
            {
                if (t == "first") { S.Go("settings"); PagePlay.Started = false; S.Go("play"); Lay(); Walk("play before the first start", S.Now.First(), "play"); PagePlay.Started = true; S.Go("settings"); continue; }
                S.Go(t);
                var set = S.Now as PageSettings;
                foreach (string part in set == null ? new[] { "" } : new[] { "graphics", "controls", "game", "all" })
                {
                    if (set != null) set.Open(part);
                    Lay();
                    var f = S.Now.First(); if (f == null) foreach (var x in S.All()) if (x is Tab && ((Tab)x).Id == t) f = x;
                    Walk((t + " " + part).Trim(), f, t);
                }
            }
        }
        // t: the tab it is in, which Back has to stay in; null: a window over it, which Back would close.
        static void Walk(string what, Stop first, string t)
        {
            var all = S.All(); var seen = new HashSet<Stop>(); var todo = new Queue<Stop>();
            if (first == null) { Bad(what + ": nothing to begin with"); return; }
            todo.Enqueue(first); seen.Add(first);
            while (todo.Count > 0)
            {
                var s = todo.Dequeue();
                foreach (NavKey k in new[] { NavKey.Up, NavKey.Down, NavKey.Left, NavKey.Right })
                {
                    if (((s is Row && ((Row)s).V != null && !(((Row)s).V is Fact)) || s is Bar) && (k == NavKey.Left || k == NavKey.Right)) continue;       // they change the value
                    Stop to = S.Near(s, k);
                    if (to != null && seen.Add(to)) todo.Enqueue(to);
                }
                if (t == null) continue;
                S.Put(s, true); S.Do(NavKey.Back); Shots.Pump();
                if (S.At != t) { Bad(what + ": Back leaves the tab"); S.Go(t); }
                if (S.Current != null && seen.Add(S.Current)) todo.Enqueue(S.Current);
            }
            foreach (var s in all) if (!seen.Contains(s) && s.Say != "") Bad(what + ": \"" + s.Say + "\" can't be reached with the arrows");
            Said(what + ": " + seen.Count + " of " + all.Count + " reached");
        }
        // The windows over the pages: everything in them too, and Back closes them.
        static void Windows1()
        {
            Controls(); Reset();
            S.Go("save"); ((PageSave)S.Now).Open("profiles"); Shots.Wait(100, delegate { return false; }); Lay();
            foreach (string p in new[] { "profiles", "backups", "import" }) { ((PageSave)S.Now).Open(p); Shots.Wait(60, delegate { return false; }); Lay(); Walk("save " + p, S.Now.First(), "save"); }
            var w = SaveEdit.Open(S, null);
            foreach (string p in w.Side.Tabs.ConvertAll(delegate (Tab x) { return x.Id; })) { w.Side.Open(p); Shots.Wait(60, delegate { return false; }); Lay(); Walk("edit " + p, w.Side.Tab, null); }
            w.Side.Open("money"); Shots.Wait(60, delegate { return false; });
            S.Put(w.Side.Tab, true); S.Do(NavKey.Back); if (S.Layers != 0) { Bad("Back doesn't close Edit save"); S.CloseAll(); }
            S.Go("online"); var on = (PageOnline)S.Now; var party = S.A.Party; string lan = S.A.S.Get("GT5_LAN"), who = S.A.S.Get("PS3_USER_NAME"); S.A.S.Set("GT5_LAN", "1"); S.A.S.Set("PS3_USER_NAME", "Marta");
            foreach (string p in new[] { "lan", "player", "parties" }) { on.Side.Open(p); if (p == "parties") Shots.Some(party); Lay(); Walk("online " + p, on.First(), "online"); }
            foreach (Action a in new Action[] { on.New, on.ByCode, delegate { PinkSlip.Open(S); } }) { a(); Shots.Wait(60, delegate { return false; }); Lay(); Walk("online window", S.Current, null); S.Do(NavKey.Back); if (S.Layers != 0) { Bad("Back doesn't close a window of Online"); S.CloseAll(); } }
            Shots.Inside(party, true); S.RefreshAll(); Lay(); Walk("online in a party", on.First(), "online"); party.Status = null; S.RefreshAll(); S.A.S.Set("GT5_LAN", lan); S.A.S.Set("PS3_USER_NAME", who);
            foreach (Action<Shell> a in new Action<Shell>[] { VerticalVideo.Open, CareerCard.Open })
            {
                S.Go("mods"); a(S); Shots.Wait(150, delegate { return false; }); Lay(); Walk("sharing " + (a == CareerCard.Open ? "career card" : "vertical video"), S.Current, null);
                if (a == CareerCard.Open) foreach (var b in In<Btn>(S.Over)) if (b.Say == T.Get("b.save")) { string cards = Path.Combine(A.P.Gt5, "screenshots", "cards"); Click(b, "career card save"); if (!Directory.Exists(cards) || Directory.GetFiles(cards, "*.png").Length == 0) Bad("the career card wasn't saved"); }
                S.Do(NavKey.Back); if (S.Layers != 0) { Bad("Back doesn't close it"); S.CloseAll(); }
            }
            foreach (var t in Tools.All(S.PageOf("mods") as PageMods))
            {
                S.Go("mods"); t.Open(); Shots.Wait(60, delegate { return false; }); Lay(); if (S.Layers == 0) continue;
                Walk("mods " + t.Id, S.Current, null);
                S.Do(NavKey.Back); if (S.Layers != 0) { Bad("Back doesn't close " + t.Id); S.CloseAll(); }
            }
        }
        // The mods' cards: every one reached by keys, opened with the mouse and closed again, its switch on and back.
        static void Cards()
        {
            S.Go("mods"); var side = ((PageMods)S.Now).Side; int n = 0, turned = 0;
            foreach (string p in new[] { "all" }.Concat(Gallery.Pages))
            {
                side.Open(p); Lay(); Walk("mods " + p, S.Now.First(), "mods"); if (p == "all") continue;
                foreach (var b in In<CardBox>(side))
                {
                    Ui.Above<Scroll>(b).Show(b); Lay(); n++; string before = File.ReadAllText(A.P.Settings);
                    if (Click(b, 0.3, "card " + b.C.Id)) { if (S.Layers != 1) Bad("the card " + b.C.Id + " doesn't open"); else { Lay(); Walk("card " + b.C.Id, S.Current, null); S.Do(NavKey.Back); if (S.Layers != 0) Bad("Back doesn't close the card " + b.C.Id); } S.CloseAll(); }
                    var w = b.Switch; if (w == null) continue;
                    bool on = w.Value; Lay(); Click(w, "switch of " + b.C.Id); turned++;
                    if (S.Layers != 0) { Bad("the switch of " + b.C.Id + " opens the card"); S.CloseAll(); }
                    if (Gallery.IsOn(A, b.C) != !on) Bad("the switch of " + b.C.Id + " changes nothing");
                    b.Switch.On(NavKey.Ok); if (Gallery.IsOn(A, b.C) != on) Bad("the switch of " + b.C.Id + " doesn't go back");
                    if (Same(File.ReadAllText(A.P.Settings)) != Same(before)) Bad("settings.bat isn't as before after the switch of " + b.C.Id);
                }
            }
            Said(n + " cards opened, " + turned + " switches used");
        }
        // Keyboard, controller and wheel: every part reached; a key taken and given back; a pedal and a button found by moving them.
        static void Controls()
        {
            S.Go("settings"); WheelPart.Made = Shots.Made();
            var k = KeysPart.Open(A); foreach (var t in k.Side.Tabs.ToArray()) { k.Side.Open(t.Id); Lay(); Walk("keys " + t.Id, t, null); }
            k.Side.Open("driving"); Lay(); S.Put(k.Side.Tab, true); S.Do(NavKey.Right); S.Do(NavKey.Ok); S.Press(Key.K, ModifierKeys.None, null); Is("PS3_KEYS", "cross:K");
            if (!S.Held(Key.K, true)) Bad("a key held down after it was taken counts again");
            S.Do(NavKey.Ok); S.Press(Key.F1, ModifierKeys.None, null); Is("PS3_KEYS", "cross:K");                                // the settings' own key stays
            S.Do(NavKey.Ok); S.Press(Key.Up, ModifierKeys.None, null); Is("PS3_KEYS", "cross:Up,up:none");                      // it leaves the other
            S.Do(NavKey.Ok); S.Do(NavKey.Down); S.Do(NavKey.Back); if (S.Taker != null) Bad("the controller's Back doesn't end the waiting"); Is("PS3_KEYS", "cross:Up,up:none");
            S.Do(NavKey.Ok); S.Press(Key.Escape, ModifierKeys.None, null); if (S.Layers == 0) Bad("Esc closes the window while a key is waited for");
            S.Do(NavKey.Undo); Is("PS3_KEYS", "up:none"); S.A.S.Set("PS3_KEYS", ""); S.A.Save(); S.CloseAll();
            var mu = MusicPart.Open(A); foreach (var t in mu.Side.Tabs.ToArray()) { mu.Side.Open(t.Id); Lay(); Walk("music " + t.Id, t, null); }
            mu.Side.Open("menus"); Lay(); var dr = Shots.Find<Drop>(S.Over, 2); dr.Open(); Lay(); S.Do(NavKey.Down); S.Do(NavKey.Ok); Is("GT5_MUSIC_DEALER_KEEP", "1"); Is("GT5_MUSIC_DEALER_DIR", "");
            Lay(); Shots.Find<Drop>(S.Over, 2).Open(); Lay(); S.Do(NavKey.Down); S.Do(NavKey.Ok); Is("GT5_MUSIC_DEALER_KEEP", ""); Is("GT5_MUSIC_DEALER_DIR", "music\\Menus");
            S.A.S.Set("GT5_MUSIC_DEALER_DIR", ""); S.A.Save(); S.CloseAll();
            VersionPart.Open(A); Lay(); Walk("version", S.Current, null); S.Do(NavKey.Back); if (S.Layers != 0) { Bad("Back doesn't close the version"); S.CloseAll(); }
            var p = PadPart.Open(A); foreach (var t in p.Side.Tabs.ToArray()) { p.Side.Open(t.Id); Lay(); Walk("controller " + t.Id, t, null); }
            p.Side.Open("buttons"); Lay(); S.Put(p.Side.Tab, true); S.Do(NavKey.Right); S.Do(NavKey.Right); File1("pad", "button circle = cross\nbutton cross = circle"); S.Do(NavKey.Undo); File1("pad", "button circle = cross"); S.CloseAll();
            foreach (string f in A.Controls.All()) A.Controls.Write(f, null);
            var w = WheelPart.Open(A); foreach (var t in w.Side.Tabs.ToArray()) { w.Side.Open(t.Id); Lay(); Walk("wheel " + t.Id, t, null); }
            w.Side.Open("main"); Lay(); S.Put(w.Side.Tab, true); S.Do(NavKey.Right); S.Do(NavKey.Down); S.Do(NavKey.Ok);
            if (w.Work.Waiting != "throttle") Bad("the throttle isn't waited for: " + w.Work.Waiting);
            var ped = WheelPart.Made[1]; ped.Axis[0] = 60000; w.Work.Tick(delegate { return true; }); ped.Axis[0] = 0;
            Is("PS3_WHEEL_THROTTLE_DEVICE", "Example Pedals"); Is("PS3_WHEEL_PEDALS", "throttle=X"); if (S.Taker != null) Bad("still waiting after the pedal");
            Lay(); S.Do(NavKey.Undo); Is("PS3_WHEEL_THROTTLE_DEVICE", ""); Is("PS3_WHEEL_PEDALS", "");
            // The row beside the tab is Circle; the two change places.
            w.Side.Open("buttons"); Lay(); S.Put(w.Side.Tab, true); S.Do(NavKey.Right); S.Do(NavKey.Ok); WheelPart.Made[0].Btn[3] = true; w.Work.Tick(delegate { return true; });
            Is("PS3_WHEEL_BUTTONS", "triangle=3,circle=4");      S.A.S.Set("PS3_WHEEL_BUTTONS", ""); S.A.Save();
            S.CloseAll(); WheelPart.Made = null;
        }
        // Reset: a switch of a menu, one of none, a key, a name, a line of the player's own.
        static void Reset()
        {
            string file = A.P.Settings, was = File.ReadAllText(file);
            foreach (var kv in new[] { "LD_SHADOWS=ultra", "PS3_DETAIL_DIST=200", "GT5_HUD_LAYOUT=x", "PS3_KEYS=cross:K", "PS3_USER_NAME=Marta", "GT5_MUSIC_RACE_DIR=music\\Races", "PS3_VIDEO_MODE=720", "PS3_WHEEL_BUTTONS=cross=2", "MY_OWN=1" })
            { int e = kv.IndexOf('='); S.A.S.Set(kv.Substring(0, e), kv.Substring(e + 1)); }
            S.A.Save(); OpenParts.Open(A, "reset");
            Is("LD_SHADOWS", ""); Is("PS3_DETAIL_DIST", ""); Is("GT5_HUD_LAYOUT", ""); Is("PS3_VIDEO_MODE", "1080"); Is("PS3_KEYS", "cross:K"); Is("PS3_USER_NAME", "Marta"); Is("GT5_MUSIC_RACE_DIR", "music\\Races");
            Is("PS3_WHEEL_BUTTONS", "cross=2"); Is("MY_OWN", "1");
            string bak = Path.ChangeExtension(file, ".bak"); if (!File.Exists(bak) || File.ReadAllText(bak).IndexOf("LD_SHADOWS=ultra", StringComparison.Ordinal) < 0) Bad("Reset kept no copy"); else File.Delete(bak);
            File.WriteAllText(file, was); S.A.S.Reload(); S.RefreshAll();
        }
        // A mod in mods\ is on without a line, and after its switch with one: the same.
        static string Same(string s) { return System.Text.RegularExpressions.Regex.Replace(s, "set \"GT5_MOD_[A-Z_]+=1\"\r?\n", ""); }
        static void Is(string key, string want) { string is1 = new Settings(A.P.Settings).Get(key); clicked++; if (is1 != want) Bad(key + " is \"" + is1 + "\", not \"" + want + "\""); }
        static void File1(string kind, string want)
        {
            var d = ControlFor.All(kind == "wheel"); string t = A.Controls.Text(A.Controls.Own(d)) ?? ""; clicked++;
            foreach (string l in want.Split('\n')) if (("\n" + t).IndexOf("\n" + l + "\n", StringComparison.Ordinal) < 0) Bad("GT5\\controls has no line \"" + l + "\":\r\n" + t);
        }
        // The shoulder buttons go through the tabs, and the pad's presses come out as they went in.
        static void Tabs()
        {
            S.Go("play");
            foreach (string t in new[] { "settings", "mods", "save", "online", "play" }) { S.Do(NavKey.Next); if (S.At != t) Bad("the shoulder button should have come to " + t + ", not " + S.At); }
            S.Do(NavKey.Prev); if (S.At != "online") Bad("the left shoulder button came to " + S.At);
            var pad = new Pad(A.Devices); uint ok = 1u << (int)NavKey.Ok, down = 1u << (int)NavKey.Down;
            if (pad.Take(ok, 0).Count != 0) Bad("a button held from before counts as a press");
            if (pad.Take(0, 20).Count != 0) Bad("letting go counts as a press");
            var l = pad.Take(ok, 40); if (l.Count != 1 || l[0] != NavKey.Ok) Bad("a press is lost");
            pad.Take(0, 60); int n = 0; for (int t = 80; t < 1080; t += 16) n += pad.Take(down, t).Count;
            if (n < 4 || n > 8) Bad("down held for a second moves " + n + " times");
            S.Go("play");
        }
    }
}
