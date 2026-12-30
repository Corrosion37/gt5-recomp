// Traffic: one lap of the Nürburgring in the player's own car, through slow cars spread over the first kilometres. GT5\scripts\career_race.py
// makes the race and reads the times.
using System;
using System.Collections.Generic;

namespace Gt5Launcher
{
    static class Traffic
    {
        static readonly string[] Cars = { "light", "medium", "heavy" }, Times = { "day", "evening", "night" };
        static readonly int[] Many = { 7, 11, 15 };

        public static void Open(Shell s)
        {
            var A = s.A; var p = new RowList(); Action<Answer> show = null; Dictionary<string, object> last = null;
            if (A.Cars.List().Count == 0) { A.Cars.Want(); s.Sheet2(T.Get("cr.traffic"), A.Cars.None(s), 860, 600, null); return; }
            show = delegate (Answer a)
            {
                if (a != null) last = a.R;
                if (last == null) return;
                p.Children.Clear();
                CareerRaces.Switch(A, p, "traffic", ModTools.True(last, "on"), show);
                Choice(A, p, "cr.cars", Cars, new[] { Many[0].ToString(), Many[1].ToString(), Many[2].ToString() }, "--cars", ModTools.Str(last, "cars"), show);
                Choice(A, p, "rm.time", Times, new[] { T.Get("cr.day"), T.Get("cr.evening"), T.Get("cr.night") }, "--time", ModTools.Str(last, "time"), show);
                var best = Js.Sub(last, "best");
                for (int i = 0; i < Cars.Length; i++)
                {
                    var b = best == null ? null : Js.Sub(best, Cars[i]);
                    if (b != null) p.Add(T.Get("cr.lapbest"), string.Format(T.Get("cr.ncars"), Many[i]), new Word(Js.Lap(Js.Int(b, "ms", 0))));
                }
                s.Settle();
            };
            s.Sheet2(T.Get("cr.traffic"), new Scroll(p), 860, -600, null);
            CareerRaces.Ask(A, show, "traffic", "show");
        }

        static void Choice(Hub A, RowList p, string name, string[] ids, string[] names, string arg, string now, Action<Answer> show)
        {
            var v = new Segments(names, Array.IndexOf(ids, now));
            v.Changed += delegate (int i) { CareerRaces.Ask(A, show, "traffic", "set", arg, ids[i]); };
            p.Add(T.Get(name), null, v);
        }
    }
}
