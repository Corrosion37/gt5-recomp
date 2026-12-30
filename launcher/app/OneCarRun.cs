// One-car run: ten races, each against a stronger field, with one car of the garage; the first race not won ends it. GT5\scripts\career_race.py
// makes the races and reads how far each run went.
using System;
using System.Collections.Generic;
using System.Globalization;

namespace Gt5Launcher
{
    static class OneCarRun
    {
        public static void Open(Shell s)
        {
            var A = s.A; var p = new RowList(); Action<Answer> show = null; Dictionary<string, object> last = null;
            if (A.Cars.List().Count == 0) { A.Cars.Want(); s.Sheet2(T.Get("cr.run"), A.Cars.None(s), 860, 600, null); return; }
            show = delegate (Answer a)
            {
                if (a != null) last = a.R;
                if (last == null) return;
                p.Children.Clear();
                bool there = ModTools.True(last, "there"); int next = Js.Int(last, "next", 1);
                if (there) CareerRaces.Switch(A, p, "run", ModTools.True(last, "on"), show);
                Action pick = delegate { Pick(s, show); };
                p.Add(T.Get("cr.car"), there ? ModTools.Str(last, "name") : null, new Goes(delegate
                {
                    if (there && next > 1) s.Ask(T.Get("cr.newrun"), T.Get("cr.newrun.t"), T.Get("cr.choose"), T.Get("b.cancel"), pick, null); else pick();
                }, T.Get("cr.choose")));
                foreach (var b in ModTools.Rows(last, "best"))
                {
                    p.Add(T.Get("cr.best"), ModTools.Str(b, "name"), new Word(string.Format(T.Get("cg.of"), Js.Int(b, "wins", 0), 10)));
                    break;
                }
                foreach (var r in ModTools.Rows(last, "races"))
                {
                    int n = Js.Int(r, "n", 0);
                    p.Add(n + "   " + ModTools.Str(r, "track"), CareerRaces.Laps(r), ModTools.True(r, "won") ? new Word(T.Get("sea.won")) : n == next ? new Word(T.Get("cr.next")) : null);
                }
                s.Settle();
            };
            s.Sheet2(T.Get("cr.run"), new Scroll(p), 860, 600, null);
            CareerRaces.Ask(A, show, "run", "show");
        }

        // The cars of the garage; the one picked begins a new run.
        static void Pick(Shell s, Action<Answer> show)
        {
            var A = s.A; var t = new Table();
            var l = s.Sheet2(T.Get("cr.car"), t, 800, 560, null);
            A.Saves.Ask("save_edit.py", new[] { "garage" }, delegate (Answer a)
            {
                if (!a.Ok) { if (a.Why != "look") A.Say(SaveWork.Line(a)); s.Close(l); return; }
                var lines = new List<Line>();
                foreach (var c in ModTools.Rows(a.R, "cars"))
                {
                    string name = ModTools.Str(c, "name"); if (name == "") name = ModTools.Str(c, "name_jp"); int pp = Js.Int(c, "pp", 0);
                    lines.Add(new Line { Id = Js.Int(c, "id", 0).ToString(CultureInfo.InvariantCulture), Name = name, Right = pp > 0 ? pp + " PP" : "" });
                }
                lines.Sort(delegate (Line x, Line y) { return string.Compare(x.Name, y.Name, StringComparison.CurrentCultureIgnoreCase); });
                t.List.Set(lines);
            });
            t.List.Pick += delegate (Line x) { s.Close(l); CareerRaces.Ask(A, show, "run", "new", "--car", x.Id); };
        }
    }
}
