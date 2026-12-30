// The event editor: what the races of the career pay and how they are driven, for all of them or for one A-Spec event. It writes the "events"
// part of GT5\mods\event-changes\mod.json (src\gt5_modevents.cpp reads it each time the game opens an event): "*" and "aspec_race/*" for all,
// "aspec_race/r<file>" for one. GT5\scripts\race_maker.py knows the events with their level and tracks.
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    static partial class EventChanges
    {
        const string Name = "event-changes", Start = "aspec_race/*";
        static readonly string[] Times = { "", "x1.5", "x2", "x3", "x5" }, Laps = { "", "x0.5", "x2", "x3", "x5" }, Skill = { "", "90", "80" }, Begin = { "", "grid", "rolling" }, Catch = { "", "0" };

        public static void Show(Shell s, Action<string> shot)
        {
            Open(s); Shots.Wait(300, delegate { return false; }); shot("events"); var c = Shots.Find<Card>(s.Over, 1); if (c != null) { c.Press(); shot("events_one"); } s.CloseAll();
        }
        static string Key(Dictionary<string, object> p) { return "aspec_race/r" + Js.Int(p, "file", 0); }
        // As the game calls it, or its place where the names aren't read yet.
        static string Called(Hub A, Dictionary<string, object> p) { string e = GamePics.Event(A.P, Js.Int(p, "file", 0)); if (e != "") return e; int n = Js.Int(p, "place", 0); return T.Get("col.cat" + Math.Max(0, Math.Min(5, n / 100 - 1))) + " " + n % 100; }
        // "x2" as it is shown.
        static string Said(string v) { return v.StartsWith("x", StringComparison.OrdinalIgnoreCase) ? "\u00d7" + v.Substring(1) : v; }
        // A field with its ready values and, at the end, one of the player's own.
        static void Pick(Hub A, RowList p, string name, string[] vals, string[] names, string now, bool own, Action again, Action<string> set)
        {
            var l = new List<string>(); for (int i = 0; i < vals.Length; i++) l.Add(i == 0 ? T.Get("original") : names != null ? names[i] : Said(vals[i]));
            int at = Array.FindIndex(vals, delegate (string x) { return string.Equals(x, now, StringComparison.OrdinalIgnoreCase); }); bool mine = at < 0;
            if (own || mine) { l.Add(mine ? Said(now) : T.Get("ev.own")); if (mine) at = vals.Length; }
            var v = new Segments(l.ToArray(), at) { Width = 470 };
            v.Changed += delegate (int i)
            {
                if (i < vals.Length) { set(vals[i]); return; }
                again(); Sheets.Type(A.Shell, T.Get(name), mine ? now : "", T.Get("ev.own.t"), 12, T.Get("b.ok"), delegate (string t) { string r = Change.Read(t); if (string.IsNullOrEmpty(r)) { A.Say(T.Get("ev.own.t")); return false; } set(r); return true; });
            };
            p.Add(T.Get(name), null, v);
        }
        static void Rows(Hub A, ModFile m, RowList p, string key, bool races, Action again)
        {
            Action<string, string, bool> put = delegate (string f, string v, bool word) { m.Set(key, f, v, word); string why = m.Save(); if (why != null) A.Say(why); A.Later(again); };
            Pick(A, p, "ev.prize", Times, null, m.Get(key, "prize"), true, again, delegate (string v) { put("prize", v, false); });
            Pick(A, p, "ev.exp", Times, null, m.Get(key, "experience"), true, again, delegate (string v) { put("experience", v, false); });
            if (key != "*" && races) Pick(A, p, "rm.laps", Laps, new[] { "", "\u00bd", "\u00d72", "\u00d73", "\u00d75" }, m.Get(key, "laps"), true, again, delegate (string v) { put("laps", v, false); });
            Pick(A, p, "ev.opp", Skill, new[] { "", T.Get("ev.milder"), T.Get("ev.easy") }, m.Get(key, "opponents"), false, again, delegate (string v) { put("opponents", v, false); });
            Pick(A, p, "ev.catch", Catch, new[] { "", T.Get("off") }, m.Get(key, "catch_up"), false, again, delegate (string v) { put("catch_up", v, false); });
            if (!races) return;
            // The start is a word, and for the career's own races only.
            string sk = key == "*" ? Start : key, field = m.Get(sk, "start") == "" && m.Get(sk, "start_type") != "" ? "start_type" : "start", now = m.Get(sk, field).ToLowerInvariant(); if (now.StartsWith("rolling")) now = "rolling";
            Pick(A, p, "ev.start", Begin, new[] { "", T.Get("ev.start.grid"), T.Get("ev.start.rolling") }, now, false, again, delegate (string v) { m.Set(sk, "start_type", "", true); m.Set(sk, "start", v, true); string why = m.Save(); if (why != null) A.Say(why); A.Later(again); });
        }
        // What is changed about an event, in a line.
        static string Line(ModFile m, string key)
        {
            var l = new List<string>(); string v = m.Get(key, "prize"); if (v != "") l.Add(T.Get("cr.prize") + " " + Said(v)); v = m.Get(key, "experience"); if (v != "") l.Add(T.Get("ev.exp") + " " + Said(v));
            v = m.Get(key, "laps"); if (v != "") l.Add(T.Get("rm.laps") + " " + Said(v)); if (l.Count == 0) l.Add(T.Get("ev.changed")); return string.Join("  \u00b7  ", l.ToArray());
        }
        class Card : Stop
        {
            readonly Border ring;
            public Card(Hub A, ModFile m, Dictionary<string, object> p, Action open)
            {
                const double W = 232, H = 112; bool own = m.Has(Key(p)); string name = Called(A, p); Say = name; Cursor = System.Windows.Input.Cursors.Hand; Width = W; BorderThickness = new Thickness(0); Padding = new Thickness(0); Margin = new Thickness(0, 0, 14, 18); Click += open;
                var g = new Grid { Height = H }; var tracks = Js.Strings(p, "tracks"); g.Children.Add(RaceLook.Scene(A.P, tracks.Count == 0 ? "" : Real(tracks[0]), null, W, H)); CarCard.Corner(g, string.Format(T.Get("rm.level"), Js.Int(p, "level", 0))); if (own) g.Children.Add(new Border { HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(10), Width = 10, Height = 10, CornerRadius = new CornerRadius(5), Background = Ui.Red });
                ring = new Border { CornerRadius = new CornerRadius(8), BorderThickness = new Thickness(2), IsHitTestVisible = false }; g.Children.Add(ring); var q = new StackPanel(); q.Children.Add(g);
                var line = Ui.Bold(name, 14, Ui.Text); line.ToolTip = name; line.Margin = new Thickness(2, 8, 2, 0); q.Children.Add(line);
                var u = Ui.Label(own ? Line(m, Key(p)) : string.Join(", ", Js.Strings(p, "names").ToArray()), 12.5, own ? Ui.Text : Ui.Dim); u.ToolTip = u.Text; u.Margin = new Thickness(2, 2, 2, 0); q.Children.Add(u); Child = q;
            }
            protected override void Look() { if (ring != null) ring.BorderBrush = mark ? Ui.Text : over ? Ui.Dim : Ui.None; }
        }
        // "r_mini": the track driven the other way round.
        static string Real(string t) { return t.StartsWith("r_") ? t.Substring(2) : t; }

        public static void Open(Shell s)
        {
            var A = s.A; var m = new ModFile(A, Name, "events", true); if (m.Bad) { A.Say(T.Get("mods.in.f.badjson")); return; }
            var p = new StackPanel { Margin = new Thickness(4, 0, 12, 12) }; var scroll = new Scroll(p); List<Dictionary<string, object>> events = null; Action show = null;
            show = delegate
            {
                double at = scroll.View.VerticalOffset; int mark = Kept.Of(s, p); p.Children.Clear(); var top = new DockPanel { Margin = new Thickness(0, 0, 0, 4) }; p.Children.Add(top);
                if (m.Part.Count > 0) { var clear = new Btn(T.Get("ev.clear"), Look2.Plain, delegate
                {
                    Action all = delegate { foreach (string k in new List<string>(m.Part.Keys)) m.Remove(k); string why = m.Save(); if (why != null) A.Say(why); A.Later(show); };
                    if (m.Part.Count < 2 || A.Look) all(); else s.Ask(T.Get("ev.clear") + "?", null, T.Get("b.yes"), T.Get("b.cancel"), all, null);
                }); DockPanel.SetDock(clear, Dock.Right); top.Children.Add(clear); }
                var h = CarCard.Head(T.Get("ev.all")); h.VerticalAlignment = VerticalAlignment.Center; top.Children.Add(h); var rows = new RowList { Margin = new Thickness(10, 0, 0, 0) }; Rows(A, m, rows, "*", true, show); p.Children.Add(rows);
                int cat = -1; WrapPanel w = null;
                if (events != null) foreach (var e in events)
                {
                    var e1 = e; int c = Js.Int(e, "place", 0) / 100 - 1; if (c != cat) { cat = c; var hc = CarCard.Head("A-Spec, " + T.Get("col.cat" + Math.Max(0, Math.Min(5, c)))); hc.Margin = new Thickness(0, 24, 0, 12); p.Children.Add(hc); w = new WrapPanel { Margin = new Thickness(0, 0, -14, 0) }; p.Children.Add(w); }
                    w.Children.Add(new Card(A, m, e, delegate { One(s, m, e1, show); }));
                }
                s.Settle(); scroll.View.ScrollToVerticalOffset(at); Kept.Back(s, p, mark);
            };
            s.Sheet2(T.Get("mk.events"), scroll, 1048, 640, null); show(); A.Saves.Ask("race_maker.py", new[] { "places" }, delegate (Answer a) { if (!a.Ok) return; events = ModTools.Rows(a.R, "places"); show(); });
        }
        static void One(Shell s, ModFile m, Dictionary<string, object> e, Action then)
        {
            var A = s.A; string key = Key(e); var p = new StackPanel { Margin = new Thickness(4, 0, 12, 12) }; var tracks = Js.Strings(e, "tracks"); var names = Js.Strings(e, "names"); bool endless = Js.Int(e, "place", 0) >= 600; Action show = null;
            show = delegate
            {
                int mark = Kept.Of(s, p); p.Children.Clear(); var w = new WrapPanel { Margin = new Thickness(0, 0, -10, 4) }; double each = Math.Floor((868 - 10 * Math.Min(3, tracks.Count)) / (double)Math.Max(1, Math.Min(3, tracks.Count))); if (tracks.Count == 1) each = 440;
                for (int i = 0; i < tracks.Count; i++) { var q = new StackPanel { Width = each, Margin = new Thickness(0, 0, 10, 12) }; q.Children.Add(RaceLook.Scene(A.P, Real(tracks[i]), null, each, tracks.Count > 3 ? 90 : 112)); var t = Ui.Label(i < names.Count ? names[i] : "", 13, Ui.Dim); t.Margin = new Thickness(2, 5, 0, 0); q.Children.Add(t); w.Children.Add(q); }
                p.Children.Add(w); var rows = new RowList { Margin = new Thickness(10, 0, 0, 0) }; Rows(A, m, rows, key, !endless, show); p.Children.Add(rows);
                if (m.Has(key)) p.Children.Add(new Btn(T.Get("ev.same"), Look2.Plain, delegate { m.Remove(key); string why = m.Save(); if (why != null) A.Say(why); A.Later(show); }) { HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 16, 10, 0) });
                s.Settle(); Kept.Back(s, p, mark);
            };
            s.Sheet2(Called(A, e) + ", " + string.Format(T.Get("rm.level"), Js.Int(e, "level", 0)), new Scroll(p), 960, 640, then); show();
        }
    }
}
