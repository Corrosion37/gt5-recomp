// Rivals: twelve drivers to beat one after the other, each car for the taking once its driver is beaten. GT5\scripts\career_race.py makes
// the races and reads who won; the race that is next stands in GT Mode's first A-Spec event, and the game takes it from there by itself.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows.Controls;

namespace Gt5Launcher
{
    // What the windows of the career's races have in common.
    static class CareerRaces
    {
        const string Script = "career_race.py";
        // on, off, new, set and show touch nothing of the save: they go while the game runs too.
        // One after the other: of two quick presses the second counts.
        static readonly Queue<Action> line = new Queue<Action>(); static bool asking;
        static void Next() { if (!asking && line.Count > 0) { asking = true; line.Dequeue()(); } }
        public static void Ask(Hub A, Action<Answer> ok, params string[] args)
        {
            line.Enqueue(delegate { One(A, ok, args); }); Next();
        }
        static void One(Hub A, Action<Answer> ok, string[] args)
        {
            A.Saves.Ask(Script, args, delegate (Answer a)
            {
                asking = false; Next();
                if (a.Ok) { ok(a); return; }
                if (a.Why != "look") A.Say(a.Why == "notgame" ? T.Get("cr.notgame") : SaveWork.Line(a));
                ok(null);
            });
        }
        public static void Change(Hub A, Action<Answer> ok, params string[] args) { A.Saves.Change(Script, args, ok, null); }
        // The switch, with the place in the game under it.
        public static void Switch(Hub A, RowList p, string kind, bool on, Action<Answer> then)
        {
            var v = new OnOff(on, T.Get("on"), T.Get("off"));
            v.S.Changed += delegate (bool now) { Ask(A, then, kind, now ? "on" : "off"); };
            p.Add(T.Get("sea.ingame"), T.Get("cr.where"), v);
        }
        public static string Laps(Dictionary<string, object> r)
        {
            int n = Js.Int(r, "laps", 0); return string.Format(T.Get(n == 1 ? "cr.lap" : "cr.laps"), n);
        }
    }

    static class Rivals
    {
        public static void Open(Shell s)
        {
            var A = s.A; var p = new RowList(); Layer l = null; Action<Answer> show = null; Dictionary<string, object> last = null;
            if (A.Cars.List().Count == 0) { A.Cars.Want(); s.Sheet2(T.Get("cr.rivals"), A.Cars.None(s), 860, 600, null); return; }
            show = delegate (Answer a)
            {
                if (a != null) last = a.R;
                if (last == null) return;
                p.Children.Clear();
                CareerRaces.Switch(A, p, "rivals", ModTools.True(last, "on"), show);
                int next = Js.Int(last, "next", 1);
                foreach (var r in ModTools.Rows(last, "rivals"))
                {
                    int n = Js.Int(r, "n", 0); Value v = null;
                    if (ModTools.True(r, "given")) v = new Word(T.Get("sea.got"));
                    else if (ModTools.True(r, "won")) v = new Buttons(new Btn(T.Get("sea.claim"), Look2.Main, delegate
                    {
                        CareerRaces.Change(A, delegate (Answer b) { A.Say(T.Get("sea.gift")); show(b); }, "rivals", "claim", n.ToString(CultureInfo.InvariantCulture));
                    }) { Width = Ui.Col });
                    else if (n == next) v = new Word(T.Get("cr.next"));
                    string power = string.Format(T.Get("cr.power"), Js.Int(r, "limit", 0));
                    string car = ModTools.Str(r, "car_name"); if (ModTools.True(r, "won") || ModTools.True(r, "given")) p.Add(n + "   " + ModTools.Str(r, "name"), car, v);
                    else p.Add(n + "   " + ModTools.Str(r, "name"), car + "  \u00b7  " + ModTools.Str(r, "track") + "  \u00b7  " + CareerRaces.Laps(r) + "  \u00b7  " + power, v);
                }
                if (ModTools.True(last, "there"))
                    p.Add(T.Get("cr.again"), null, new Buttons(new Btn(T.Get("cr.new"), Look2.Plain, delegate
                    {
                        s.Ask(T.Get("cr.again"), T.Get("cr.again.t"), T.Get("cr.new"), T.Get("b.cancel"), delegate { CareerRaces.Ask(A, show, "rivals", "new"); }, null);
                    }) { Width = Ui.Col }));
                s.Settle();
            };
            l = s.Sheet2(T.Get("cr.rivals"), new Scroll(p), 860, 600, null);
            CareerRaces.Ask(A, show, "rivals", "show");
        }
    }
}
