// Race the ghosts (GT5_GHOST_RACE): the laps that drive along with the player, and where new ones come from: the save, a code, a file.
// GT5\scripts\ghostrace.py keeps them in GT5\ghostrace; the game reads them when a drive begins, so this works while it runs.
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    class GhostRace
    {
        const string Tool = "ghostrace.py", Key = "GT5_GHOST_RACE", File1 = "GT5 ghost (*.gt5ghost)|*.gt5ghost";
        readonly Shell S; readonly Grid place = new Grid(); bool closed;
        Table t; int laps;
        Hub A { get { return S.A; } }
        static SetRow Row1 { get { foreach (var r in SettingsTable.Rows) if (r.Key == Key) return r; return null; } }
        GhostRace(Shell s) { S = s; }
        public static void Open(Shell s)
        {
            var w = new GhostRace(s);
            s.Sheet2(T.Of(Row1.Name), w.place, 860, 620, delegate { w.closed = true; });
            w.Read();
        }

        void Put(FrameworkElement e) { t = null; place.Children.Clear(); place.Children.Add(e); S.Settle(); S.PutFirst(place); }
        void Read()
        {
            if (place.Children.Count == 0) Put(new Nothing("...", null));
            A.Saves.Ask(Tool, new[] { "list" }, delegate (Answer a)
            {
                if (closed) return;
                if (!a.Ok) { Put(new Nothing(a.Why == "look" ? "" : SaveWork.Line(a), null)); return; }
                var l = ModTools.Rows(a.R, "laps"); laps = l.Count;
                if (laps == 0) Put(new Nothing(T.Get("gr.none"), Add(Look2.Main), "empty")); else Show(l);
            });
        }
        // By track, the fastest first; those that don't drive say so.
        void Show(List<Dictionary<string, object>> all)
        {
            var l = new List<Line>(); string was = null;
            foreach (var g in all)
            {
                string track = ModTools.Str(g, "course"), name = ModTools.Str(g, "name"), car = ModTools.Str(g, "car"), code = ModTools.Str(g, "course_code");
                if (code != was) l.Add(new Line { Head = true, Name = track == "" ? "?" : track }); was = code;
                l.Add(new Line { Id = ModTools.Str(g, "id"), Name = name != "" ? name : car != "" ? car : "?", More = PageMods.Under(name != "" ? car : "", ModTools.True(g, "drives") ? "" : T.Get("gr.slow")),
                                 Right = ModTools.Str(g, "time"), Find = track + " " + name + " " + car });
            }
            if (t == null) Make();
            t.List.Set(l);
        }
        void Make()
        {
            var add = Add(Look2.Plain); add.Margin = new Thickness(12, 0, 0, 0); var t = new Table(add);
            t.List.Menu = delegate (Line x) { return new[] { new Entry(T.Get("b.remove"), delegate { Change(new[] { "remove", x.Id }, null); }) }; };
            t.List.Pick += delegate { t.List.OpenMenu(); };
            Put(t); this.t = t;
        }
        Btn Add(Look2 look)
        {
            Btn b = null;
            b = new Btn(T.Get("sv.h.add"), look, delegate
            {
                Rect r = Ui.Where(b, S);
                S.OpenMenu(new Rect(r.Right - 220, r.Top, 220, r.Height), 220, new[] {
                    new Entry(T.Get("gr.mine"), Mine),
                    new Entry(T.Get("sv.code"), delegate { Codes.Ask(S, T.Get("sv.h.add"), delegate (string c) { Take("code", c); }); }),
                    new Entry(T.Get("rm.load"), delegate { string f = Files2.One(File1); if (f != null) Take("file", f); }) });
            }) { Height = 38 };
            return b;
        }
        // The ghosts of the save, as Time Trial has them.
        void Mine()
        {
            A.Saves.Ask("ghosts.py", new[] { "list" }, delegate (Answer a)
            {
                if (closed) return;
                if (!a.Ok) { if (a.Why != "look") S.Say(SaveWork.Line(a)); return; }
                var l = new List<Line>(); Layer sheet = null;
                foreach (var g in ModTools.Rows(a.R, "ghosts"))
                    if (ModTools.Str(g, "slot") != "" && ModTools.True(g, "file_exists")) l.Add(new Line { Id = ModTools.Str(g, "slot"), Name = ModTools.Str(g, "course") == "" ? "?" : ModTools.Str(g, "course"), More = PageMods.Under(ModTools.Str(g, "car"), ModTools.Str(g, "date")), Right = ModTools.Str(g, "time") });
                if (l.Count == 0) { S.Say(T.Get("sv.h.none")); return; }
                var t = new Table(); t.List.Set(l); t.List.Pick += delegate (Line x) { S.Close(sheet); Take("slot", x.Id); };
                sheet = S.Sheet2(T.Get("gr.mine"), t, 760, 560, null);
            });
        }
        void Take(string kind, string what)
        {
            Change(new[] { "add", kind, what }, delegate (Answer a)
            {
                // The first one: it is there to be raced.
                if (laps == 0 && !A.Rows.IsOn(Row1)) { A.S.Set(Key, "1"); A.Saved(Key); }
                S.Say(T.Get(ModTools.True(a.R, "new") ? "gr.added" : "sv.f.again"));
            });
        }
        void Change(string[] args, Action<Answer> ok)
        {
            A.Saves.Ask(Tool, args, delegate (Answer a)
            {
                if (a.Ok) { if (ok != null) ok(a); } else if (a.Why != "look") S.Say(SaveWork.Line(a));
                if (!closed) Read();
            });
        }
    }
}
