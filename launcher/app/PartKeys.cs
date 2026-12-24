// The keyboard: which key does what (KeySet has the rules), and the port's own keys.
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    class KeysPart
    {
        static readonly string[] Driving = { "cross", "square", "left", "right", "r2", "l2", "circle", "triangle", "l1" },
            Buttons1 = { "r1", "l3", "r3", "select", "start", "up", "down" },
            Sticks = { "lstick_up", "lstick_down", "lstick_left", "lstick_right", "rstick_up", "rstick_down", "rstick_left", "rstick_right" },
            Used = { "lstick_left", "lstick_right", "rstick_up", "rstick_down" },            // the sticks' directions the game does something with
            Dfgt = { "wheel_plus", "wheel_minus", "wheel_dial_right", "wheel_dial_left", "wheel_enter" };
        readonly Hub A; readonly Shell s; readonly KeySet keys; readonly Side side; public Side Side { get { return side; } }
        readonly Dictionary<string, Catch> boxes = new Dictionary<string, Catch>();
        readonly Dictionary<string, Row> rows = new Dictionary<string, Row>();
        readonly Btn reset;
        string wait = ""; bool add;

        public static KeysPart Open(Hub A) { return new KeysPart(A); }
        KeysPart(Hub a)
        {
            A = a; s = a.Shell; keys = new KeySet(A.S, A.Save);
            side = new Side(196, new Thickness(-14, 0, 28, 0), new Thickness(0, -4, 0, 0));
            side.Part("driving", T.Get("kp.driving")); side.Part("buttons", T.Get("kp.buttons")); side.Part("sticks", T.Get("kp.sticks"));
            if (A.S.Get("PS3_WHEEL_MODEL") == "dfgt") side.Part("dfgt", "Driving Force GT");       // the game reads these only from such a wheel
            side.Part("own", T.Get("kp.own"));
            side.Fill = Fill;
            reset = new Btn(T.Get("b.reset"), Look2.Text, delegate
            {
                Stop();
                s.Ask(T.Get("kp.title"), T.Get("kp.resetask"), T.Get("b.reset"), T.Get("b.cancel"), delegate { keys.Reset(); Show(); s.Put(side.Tab, s.ByKeys); }, null);
            }) { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(6, 18, 0, 0) };
            side.AtLeft(reset);
            var box = new Grid(); box.Children.Add(side);
            s.Sheet2(T.Get("kp.title"), box, 1000, 620, Stop);
            side.Open("driving"); s.Put(side.Tab, s.ByKeys);
        }

        void Fill(string part)
        {
            Stop(); boxes.Clear(); rows.Clear();
            if (part == "own") foreach (var o in KeySet.Own) Add(o[0], T.Get(o[1]), null);
            else if (part == "sticks") foreach (string b in Sticks) Add(b, T.Get("kb.b." + b), Array.IndexOf(Used, b) >= 0 ? T.Get("kb.a." + b) : null);
            else foreach (string b in part == "driving" ? Driving : part == "buttons" ? Buttons1 : Dfgt) Add(b, T.Get((part == "dfgt" ? "kb.b." : "kb.a.") + b), part == "dfgt" ? null : T.Get("kb.b." + b));
            Show();
        }
        void Add(string id, string name, string beside)
        {
            var c = new Catch(beside, 220, delegate { Wait(id, false); });
            Value v = c;
            if (id == "GT5_MENU_KEY") c.Margin = new Thickness(0, 0, 34, 0);
            else v = new WithMenu(c, delegate
            {
                var l = new List<Entry>();
                if (!keys.Full(id)) l.Add(new Entry(T.Get("kp.add"), delegate { Wait(id, true); }));
                if (keys.CanClear(id)) l.Add(new Entry(T.Get("kp.none"), delegate { keys.Clear(id); Show(); }));
                return l;
            });
            var r = side.Add(id, name, null, v); r.Undo = delegate { Stop(); keys.Default(id); Show(); };
            boxes[id] = c; rows[id] = r;
        }
        void Show()
        {
            foreach (var kv in boxes)
            {
                bool w = kv.Key == wait; var l = keys.Of(kv.Key);
                kv.Value.Show(w ? T.Get("kp.press") : l.Count == 0 ? T.Get("none") : string.Join("  /  ", l.ToArray()), w);
                rows[kv.Key].Changed = keys.Changed(kv.Key);
            }
            reset.Visibility = keys.AnyChanged ? Visibility.Visible : Visibility.Collapsed;
        }
        void Stop() { wait = ""; s.Taker = null; Show(); }
        void Wait(string id, bool more)
        {
            if (wait == id) { Stop(); return; }                     // pressed once more: never mind
            wait = id; add = more; s.Taker = Take; Show();
        }
        // k: the game's name of the key; null: one it doesn't know; Esc ends the waiting (it is the game's quit key).
        void Take(string k)
        {
            if (k == null) return;
            string id = wait; Stop();
            if (k != "Esc" && !keys.Take(id, k, add)) s.Say(T.Get("kp.not"));
            Show();
        }
    }
}
