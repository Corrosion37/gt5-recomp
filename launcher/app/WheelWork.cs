// Setting up a wheel, its pedals and its shifter: which part of which controller is what, found by moving it. Written at once: into settings.bat's
// switches, as the game's own menu does. Without a window: PartWheel.cs shows it, the tests move made-up controllers.
using System;
using System.Collections.Generic;
using System.Globalization;

namespace Gt5Launcher
{
    class WheelWork
    {
        public static readonly string[] Gears = { "gear1", "gear2", "gear3", "gear4", "gear5", "gear6", "gearr" };
        public static readonly string[] Switches = { "PS3_WHEEL", "PS3_WHEEL_STEER", "PS3_WHEEL_PEDALS", "PS3_WHEEL_BUTTONS", "PS3_WHEEL_PEDAL_DEVICE", "PS3_WHEEL_BUTTON_DEVICE",
            "PS3_WHEEL_THROTTLE_DEVICE", "PS3_WHEEL_BRAKE_DEVICE", "PS3_WHEEL_CLUTCH_DEVICE", "PS3_WHEEL_SHIFTER_DEVICE" };
        readonly Func<string, string> get;
        readonly Action<string, string> set;
        public readonly ControlFiles Files;
        public readonly List<DiDevice> Devs = new List<DiDevice>();
        public DiDevice Wheel;                         // the controller the game takes as the wheel; null: none
        public WheelSetup Setup = new WheelSetup();
        public PedalRead[] Reads = { new PedalRead(), new PedalRead(), new PedalRead() };
        public string Waiting = "";                    // the part that is waited for: "steer", "throttle", "brake", "clutch", "shifter", "button <name>"
        public int Gear;                               // the shifter: the gear that comes next (0: 1st .. 6: reverse)
        public Action Changed = delegate { };          // a part has another place now, or the waiting began or ended
        public Action<string> Say = delegate { };
        public Func<DateTime> Clock = delegate { return DateTime.Now; };

        public WheelWork(Func<string, string> get, Action<string, string> set, ControlFiles files) { this.get = get; this.set = set; Files = files; Read(); }

        // The switches and the wheel's file as they are now, and what the game makes of them.
        public void Read()
        {
            Setup = WheelSetup.From(get, null);        // the wheel decides which file counts, and its file can't change which wheel it is
            Wheel = WheelMath.GameWheel(Devs, Setup, get);
            string f = Wheel == null ? "" : Files.Used(Device());
            Setup = WheelSetup.From(get, f == "" ? null : ControlFiles.Lines(Files.Text(f)));
            Wheel = WheelMath.GameWheel(Devs, Setup, get);
            Reads = WheelMath.Resolve(Setup, Devs, Wheel);
        }
        public ControlFor Device() { var d = ControlFor.One(true, Wheel.Vid, Wheel.Pid); d.Name = Wheel.Name; return d; }
        // What Windows lists now. One that was there before keeps its readings.
        public void List(List<DiDevice> now)
        {
            var next = new List<DiDevice>();
            foreach (var n in now) { var d = Devs.Find(delegate (DiDevice x) { return x.Inst == n.Inst; }); if (d != null) { d.Take(n); next.Add(d); } else next.Add(n); }
            Devs.Clear(); Devs.AddRange(next); Read(); Changed();
        }
        // The newest readings (read: fills one in). A split axis or a clutch that rests in the middle is only known once the axes rest.
        public void Tick(Func<DiDevice, bool> read)
        {
            bool fresh = false;
            foreach (var d in Devs) { bool had = d.Rest != null; read(d); if (!had && d.Rest != null) fresh = true; }
            if (fresh) { Read(); Changed(); }
            if (Waiting != "") Watch();
        }

        // -- waiting for a part to be moved --
        readonly Dictionary<DiDevice, int[]> axes = new Dictionary<DiDevice, int[]>();
        readonly Dictionary<DiDevice, bool[]> btns = new Dictionary<DiDevice, bool[]>();
        DateTime until;
        DiDevice gearDev;
        public void Begin(string part)
        {
            Waiting = part; Gear = 0; gearDev = null;
            until = Clock().AddSeconds(part == "shifter" ? 30 : 15);
            Snapshot(); Changed();
        }
        public void Stop() { if (Waiting == "") return; Waiting = ""; Changed(); }
        void End(string line) { Waiting = ""; Changed(); if (line != "") Say(line); }
        void Snapshot()
        {
            axes.Clear(); btns.Clear();
            foreach (var d in Devs) if (d.Ok) { axes[d] = (int[])d.Axis.Clone(); btns[d] = (bool[])d.Btn.Clone(); }
        }
        // A button pressed since then (not one that was held), else -1.
        int Pressed(out DiDevice on)
        {
            on = null;
            foreach (var d in Devs)
            {
                bool[] b;
                if (!d.Ok || !btns.TryGetValue(d, out b)) continue;
                for (int i = 0; i < 128; i++) if (d.Btn[i] && !b[i]) { on = d; return i; }
                for (int i = 0; i < 128; i++) if (!d.Btn[i]) b[i] = false;   // let go: a new press counts
            }
            return -1;
        }
        void Watch()
        {
            if (Clock() > until) { End(Waiting == "shifter" && Gear > 0 ? "" : T.Get("wh.nothing")); return; }
            int pedal = Array.IndexOf(WheelSetup.PedalWord, Waiting);
            if (Waiting == "steer" || pedal >= 0)
            {
                int axis, from;
                var d = WheelMath.Moved(Devs, axes, pedal < 0 ? 0.08f : 0.3f, out axis, out from);
                if (d == null) return;
                if (pedal < 0) TakeSteer(d, axis); else TakePedal(pedal, d, axis, from);
                return;
            }
            DiDevice on; int btn = Pressed(out on);
            if (btn < 0) return;
            if (Waiting == "shifter") TakeGear(on, btn); else TakeButton(Waiting.Substring(7), on, btn);
        }

        // What a *_DEVICE switch names a controller by: its name, or its VID:PID (which the game matches as well) when the name is empty or can't go
        // through settings.bat unchanged (a letter outside plain ASCII; % " ! which a .bat line drops).
        public static string MatchOf(DiDevice d)
        {
            string n = (d.Name ?? "").Trim();
            if (n == "") return d.VidPid;
            foreach (char c in n) if (c < 0x20 || c > 0x7E || c == '%' || c == '"' || c == '!') return d.VidPid;
            return n;
        }
        static bool Own(string from) { string f = from.Trim().ToLowerInvariant(); return f != "" && f != "wheel"; }

        void TakeSteer(DiDevice d, int axis)
        {
            if (d != Wheel) set("PS3_WHEEL", d.VidPid);         // that controller becomes the wheel
            set("PS3_WHEEL_STEER", axis == 0 ? "" : DInput.AxisNames[axis]);
            Read(); End("");
        }
        void TakePedal(int p, DiDevice d, int axis, int from)
        {
            int rest = d.Rest != null ? d.Rest[axis] : from, pressed = d.Axis[axis];
            string where;   // the pedal's device switch: the wheel's own, the pedals' device already set, or a device of its own
            if (d == Wheel) where = Own(Setup.PedalsFrom) ? "wheel" : "";
            else if (Setup.PedalsFrom.Trim() != "" && WheelMath.Find(Devs, Setup.PedalsFrom, Wheel) == d) where = "";
            else where = MatchOf(d);
            set(WheelSetup.PedalKey[p], where);
            Setup.PedalAxis[p] = DInput.AxisNames[axis];
            if (p < 2 && WheelMath.RestsMid(rest))
            {
                // Combined pedals: one axis resting in the middle, the throttle on one side and the brake on the other; the game splits it
                // (pedals_decide). Both are named on it, the throttle reversed when it is the upper side.
                int o = 1 - p;
                set(WheelSetup.PedalKey[o], where);
                Setup.PedalAxis[o] = DInput.AxisNames[axis];
                Setup.PedalInv[0] = WheelMath.ThrottleInvCombined(p, rest, pressed);
                Setup.PedalInv[1] = false;
            }
            else Setup.PedalInv[p] = WheelMath.NeedsInv(rest, pressed);
            set("PS3_WHEEL_PEDALS", Setup.PedalsWords());
            Read(); End("");
        }
        // 1st to 6th and reverse, one after the other, all from one shifter.
        void TakeGear(DiDevice on, int btn)
        {
            if (gearDev != null && on != gearDev) { Say(T.Get("wh.other")); Snapshot(); return; }
            if (gearDev == null)
            {
                gearDev = on;
                set("PS3_WHEEL_SHIFTER_DEVICE", on == Wheel ? (Own(Setup.ButtonsFrom) ? "wheel" : "") : MatchOf(on));
                // wheel_host_win.c xd_open: 3 buttons or fewer on a shifter of its own are paddles, up and down.
                if (on != Wheel && on.Buttons > 0 && on.Buttons <= 3) { Read(); End(T.Get("wh.paddles")); return; }
            }
            set("PS3_WHEEL_BUTTONS", WheelSetup.SetWord(get("PS3_WHEEL_BUTTONS"), Gears[Gear], (btn + 1).ToString(CultureInfo.InvariantCulture)));
            Gear++;
            Snapshot(); Read();
            if (Gear >= 7) { End(""); return; }
            until = Clock().AddSeconds(20);
            Changed();
        }
        void TakeButton(string name, DiDevice d, int btn)
        {
            string v, was = Word(name);
            if (d != ButtonsDev() && d != ShifterDev() && Wheel != null && Wheel.Buttons == 0 && !Own(Setup.ButtonsFrom)) { set("PS3_WHEEL_BUTTON_DEVICE", MatchOf(d)); Read(); }   // a base without a button
            if (d == ButtonsDev()) v = (btn + 1).ToString(CultureInfo.InvariantCulture);
            else if (ShifterOwn && d == ShifterDev()) v = "s" + (btn + 1).ToString(CultureInfo.InvariantCulture);
            else { End(T.Get("wh.unread")); return; }
            string words = get("PS3_WHEEL_BUTTONS");
            // The button another one was on: the two change places, so that one press never does two things.
            foreach (string o in Named) if (o != name && !o.StartsWith("song") && !name.StartsWith("song") && Word(o) == v) words = WheelSetup.SetWord(words, o, was == "" ? "0" : was);
            set("PS3_WHEEL_BUTTONS", WheelSetup.SetWord(words, name, v));
            Read(); End("");
        }

        // -- how each part stands --
        public DiDevice ShifterDev() { return Own(Setup.ShifterFrom) ? WheelMath.Find(Devs, Setup.ShifterFrom, Wheel) : Setup.ShifterFrom.Trim() == "" ? ButtonsDev() : Wheel; }
        public bool ShifterOwn { get { return Own(Setup.ShifterFrom); } }
        public DiDevice ButtonsDev() { return Own(Setup.ButtonsFrom) ? WheelMath.Find(Devs, Setup.ButtonsFrom, Wheel) : Wheel; }

        // The buttons by their names (gears apart), as they are numbered on a wheel nobody set up: input_layer.c k_wheel_btn's order.
        public static readonly string[] Named = { "cross", "square", "circle", "triangle", "r1", "l1", "r2", "l2", "select", "start", "r3", "l3",
            "plus", "minus", "dialcw", "dialccw", "enter", "ps", "songnext", "songprev", "up", "right", "down", "left" };
        static readonly string[] Xbox = { "cross", "circle", "square", "triangle", "r1", "l1", "start", "select", "r3", "l3" };        // Logitech's G920 and G923 for Xbox
        string Usual(string name)
        {
            int n = Array.IndexOf(Named, name);
            if (Wheel != null && Wheel.Vid == 0x046D && (Wheel.Pid == 0xC262 || Wheel.Pid == 0xC26D || Wheel.Pid == 0xC26E)) n = n < 12 ? Array.IndexOf(Xbox, name) : n < 18 ? n + 7 : -1;
            else if (n >= 12) n = n < 18 ? n + 7 : -1;       // behind the seven gears; the songs and the d-pad (its hat) have none
            return n < 0 ? "" : (n + 1).ToString(CultureInfo.InvariantCulture);
        }
        static string Last(string words, string name)
        {
            string got = null;
            foreach (string t in (words ?? "").Split(new[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries))
            { int eq = t.IndexOf('='); if (eq > 0 && t.Substring(0, eq).Trim().ToLowerInvariant() == name) got = t.Substring(eq + 1).Trim().ToLowerInvariant(); }
            return got;
        }
        // The button that gives name: "3", "s3" (the shifter's), "" for none.
        public string Word(string name)
        {
            string w = Last(Setup.Buttons, name);
            if (w != null) return w == "0" || w == "none" ? "" : w;
            w = Usual(name);
            // One given to something else by name leaves the one it had by default (map_buttons_apply).
            foreach (var l in new[] { Named, Gears }) foreach (string o in l) if (w != "" && o != name && Last(Setup.Buttons, o) == w && !(ShifterOwn && o.StartsWith("gear"))) return "";
            return w;
        }
        public bool Down(string name)
        {
            string w = Word(name); int n; bool s = w.StartsWith("s");
            if (!int.TryParse(s ? w.Substring(1) : w, out n) || n < 1 || n > 128) return false;
            var d = s ? ShifterDev() : ButtonsDev();
            return d != null && d.Ok && d.Btn[n - 1];
        }
        // The gear that is in, "" for none.
        public string GearIn()
        {
            var d = ShifterDev(); string gear = "";
            if (d == null || !d.Ok || (ShifterOwn && d.Buttons > 0 && d.Buttons <= 3)) return "";
            for (int g = 0; g < 7; g++)
            {
                string v = WheelSetup.GetWord(Setup.Buttons, Gears[g]); int n;
                if (v == "") n = ShifterOwn ? g + 1 : 13 + g;            // a shifter's own 1 to 7; on the wheel, 13 to 19
                else if (!int.TryParse(v, out n)) continue;
                if (n >= 1 && n <= 128 && d.Btn[n - 1]) gear = g < 6 ? (g + 1).ToString(CultureInfo.InvariantCulture) : "R";
            }
            return gear;
        }
        // -1..1; NaN: not read
        public float SteerNow()
        {
            int a = Array.IndexOf(DInput.AxisNames, Setup.Steer != "" ? Setup.Steer : "X");
            return Wheel == null || !Wheel.Ok || a < 0 || !Wheel.Present[a] ? float.NaN : WheelMath.Steer(Wheel.Axis[a]);
        }
        public float PedalNow(int p) { var r = Reads[p]; return r.Dev == null || !r.Dev.Ok || r.Axis < 0 ? float.NaN : WheelMath.Pedal(r, Setup.DeadZone); }
        // The controller a part comes from when it isn't the wheel itself; there: it is connected.
        public string From(string part, out bool there)
        {
            int p = Array.IndexOf(WheelSetup.PedalWord, part); there = true;
            if (p >= 0)
            {
                int s = WheelMath.Source(Setup, p, Wheel);
                if (s < 0 || Setup.PedalAxis[p] == "none") return "";
                there = Reads[p].Dev != null;
                return there ? Reads[p].Dev.Name : s == 3 ? Setup.PedalsFrom : Setup.PedalFrom[p];
            }
            if (part != "shifter" || !ShifterOwn) return "";
            var d = ShifterDev(); there = d != null;
            return there ? d.Name : Setup.ShifterFrom;
        }

        // -- changed by hand --
        public bool Touched(string part)
        {
            int p = Array.IndexOf(WheelSetup.PedalWord, part);
            if (part == "steer") return Setup.Steer != "" || get("PS3_WHEEL").IndexOf(':') > 0;
            if (p >= 0) return Setup.PedalAxis[p] != "" || Setup.PedalFrom[p] != "";
            if (part == "shifter") { foreach (string g in Gears) if (Last(Setup.Buttons, g) != null) return true; return Setup.ShifterFrom != ""; }
            return Last(Setup.Buttons, part) != null;
        }
        // As it comes: out of the switches, and out of the wheel's file.
        public void Back(string part)
        {
            int p = Array.IndexOf(WheelSetup.PedalWord, part);
            if (part == "steer") { set("PS3_WHEEL_STEER", ""); if (get("PS3_WHEEL").Trim().ToLowerInvariant() != "off") set("PS3_WHEEL", ""); Drop("steer"); }
            else if (p >= 0)
            {
                set(WheelSetup.PedalKey[p], "");
                set("PS3_WHEEL_PEDALS", WheelSetup.SetWord(get("PS3_WHEEL_PEDALS"), part, "")); Drop(part);
            }
            else
            {
                string w = get("PS3_WHEEL_BUTTONS");
                if (part == "shifter") set("PS3_WHEEL_SHIFTER_DEVICE", "");
                foreach (string b in part == "shifter" ? Gears : new[] { part }) { w = WheelSetup.SetWord(w, b, ""); Drop("button " + b); }
                set("PS3_WHEEL_BUTTONS", w);
            }
            Waiting = ""; Read(); Changed();
        }
        void Drop(string line) { if (Wheel != null) Files.Set(Device(), line, ""); }
        // No such pedal, no button for it.
        public void None(string part)
        {
            int p = Array.IndexOf(WheelSetup.PedalWord, part);
            if (p < 0) set("PS3_WHEEL_BUTTONS", WheelSetup.SetWord(get("PS3_WHEEL_BUTTONS"), part, "0"));
            else { Setup.PedalAxis[p] = "none"; Setup.PedalInv[p] = false; set(WheelSetup.PedalKey[p], ""); set("PS3_WHEEL_PEDALS", Setup.PedalsWords()); }
            Waiting = ""; Read(); Changed();
        }
        public bool CanReverse(int p) { return Reads[p].Axis >= 0; }
        public void Reverse(int p)
        {
            // A pedal the game reads by itself: its axis is named as it is read now.
            if (Setup.PedalAxis[p] == "" || Setup.PedalAxis[p] == "none") { if (Reads[p].Axis < 0) return; Setup.PedalAxis[p] = DInput.AxisNames[Reads[p].Axis]; }
            Setup.PedalInv[p] = !Setup.PedalInv[p];
            set("PS3_WHEEL_PEDALS", Setup.PedalsWords());
            Read(); Changed();
        }
        // Everything as it comes. The wheel's file stays beside as .bak.
        public void Reset()
        {
            foreach (string k in Switches) set(k, "");
            Read();
            string f = Wheel == null ? "" : Files.Used(Device());
            if (f != "") { Files.Write(System.IO.Path.GetFileNameWithoutExtension(f) + ".bak", Files.Text(f)); Files.Write(f, null); }
            Waiting = ""; Read(); Changed();
        }

        // -- to a friend and back --
        // The wheel as a file: what its own says, with the switches' words over it, as the game reads it.
        public string Export()
        {
            var d = Device(); string f = Files.Own(d), t = f != "" ? Files.Text(f) : Files.Begin(d);
            t = ControlFiles.With(t, "steer", (Setup.Steer != "" ? Setup.Steer : "X").ToLowerInvariant());
            for (int p = 0; p < 3; p++)
                if (Setup.PedalAxis[p] != "")
                    t = ControlFiles.With(t, WheelSetup.PedalWord[p], Setup.PedalAxis[p] == "none" ? "none" : Setup.PedalAxis[p].ToLowerInvariant() + (Setup.PedalInv[p] ? " inverted" : ""));
            foreach (var l in new[] { Gears, Named })
                foreach (string b in l) { string w = Last(Setup.Buttons, b); if (w != null) t = ControlFiles.With(t, "button " + b, w == "0" ? "none" : w); }
            return t;
        }
        // A file was taken in: what it says counts, not the switches' words for the same parts.
        public void Yield(Dictionary<string, string> lines)
        {
            string pedals = get("PS3_WHEEL_PEDALS"), buttons = get("PS3_WHEEL_BUTTONS");
            foreach (string k in lines.Keys)
            {
                if (k == "steer") set("PS3_WHEEL_STEER", "");
                if (Array.IndexOf(WheelSetup.PedalWord, k) >= 0) pedals = WheelSetup.SetWord(pedals, k, "");
                if (k.StartsWith("button ")) buttons = WheelSetup.SetWord(buttons, k.Substring(7).Trim(), "");
            }
            set("PS3_WHEEL_PEDALS", pedals); set("PS3_WHEEL_BUTTONS", buttons);
            Read(); Changed();
        }
    }
}
