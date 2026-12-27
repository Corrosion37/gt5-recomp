// How the game reads a wheel, its pedals and its shifter: the switches of settings.bat with the lines of a file in GT5\controls (WheelSetup),
// and what wheel_host_win.c makes of them with the controllers there are (WheelMath). Without a window.
using System;
using System.Collections.Generic;
using System.Text.RegularExpressions;

namespace Gt5Launcher
{
    // ---- The switches and the wheel's profile, as the game reads them -----------------------------------------------
    // A pedal: where it is read from ("" = as the game decides: its own device, else the pedals' device, else the wheel;
    // "wheel" = the wheel's own; else part of a device's name or its VID:PID), its axis ("" = not named: the game's
    // default; "none"; "X".."S1") and whether it is reversed ("inv": the other end is released).
    class WheelSetup
    {
        public string Wheel = "", Steer = "", PedalsFrom = "", ButtonsFrom = "", ShifterFrom = "";
        public string Buttons = "";          // the profile's button words, then PS3_WHEEL_BUTTONS' (a later word wins)
        public readonly string[] PedalFrom = { "", "", "" };
        public readonly string[] PedalAxis = { "", "", "" };
        public readonly bool[] PedalInv = new bool[3];
        public readonly bool[] Curve = new bool[3];   // the profile has a curve for that pedal (it replaces the dead zone)
        public int DeadZone = 2;

        public static readonly string[] Switches = { "PS3_WHEEL", "PS3_WHEEL_STEER", "PS3_WHEEL_PEDALS", "PS3_WHEEL_BUTTONS", "PS3_WHEEL_PEDAL_DEVICE",
            "PS3_WHEEL_BUTTON_DEVICE", "PS3_WHEEL_THROTTLE_DEVICE", "PS3_WHEEL_BRAKE_DEVICE", "PS3_WHEEL_CLUTCH_DEVICE", "PS3_WHEEL_SHIFTER_DEVICE",
            "PS3_WHEEL_PEDAL_DEADZONE", "PS3_WHEEL_RANGE", "PS3_WHEEL_FFB", "PS3_WHEEL_FFB_INVERT" };
        public static readonly string[] PedalKey = { "PS3_WHEEL_THROTTLE_DEVICE", "PS3_WHEEL_BRAKE_DEVICE", "PS3_WHEEL_CLUTCH_DEVICE" };
        public static readonly string[] PedalWord = { "throttle", "brake", "clutch" };

        // get: a switch's value; prof: the wheel's profile lines (ReadProfile), or null.
        public static WheelSetup From(Func<string, string> get, Dictionary<string, string> prof)
        {
            var w = new WheelSetup();
            w.Wheel = (get("PS3_WHEEL") ?? "").Trim();
            w.Steer = AxisWord(get("PS3_WHEEL_STEER"));
            if (w.Steer == "" && prof != null) w.Steer = AxisWord(Val(prof, "steer"));
            if (w.Steer == "NONE") w.Steer = "";
            w.PedalsFrom = (get("PS3_WHEEL_PEDAL_DEVICE") ?? "").Trim();
            w.ButtonsFrom = (get("PS3_WHEEL_BUTTON_DEVICE") ?? "").Trim();
            w.ShifterFrom = (get("PS3_WHEEL_SHIFTER_DEVICE") ?? "").Trim();
            for (int p = 0; p < 3; p++) w.PedalFrom[p] = (get(PedalKey[p]) ?? "").Trim();
            // PS3_WHEEL_PEDALS, then the profile's: the first word for a pedal counts (wheel_host_win.c pedals_setting)
            string words = (get("PS3_WHEEL_PEDALS") ?? "").ToLowerInvariant();
            for (int p = 0; p < 3; p++)
            {
                int at = words.IndexOf(PedalWord[p] + "=", StringComparison.Ordinal);
                string v = null;
                if (at >= 0)
                {
                    v = words.Substring(at + PedalWord[p].Length + 1);
                    int end = v.IndexOfAny(new[] { ',', ';', ' ' });
                    if (end >= 0) v = v.Substring(0, end);
                }
                else if (prof != null && Val(prof, PedalWord[p]) != "") v = Val(prof, PedalWord[p]);
                if (prof != null) w.Curve[p] = Val(prof, "curve " + PedalWord[p]) != "";
                if (v == null) continue;
                string up = v.Trim().ToUpperInvariant();
                string ax = AxisWord(up);
                if (ax == "") continue;   // the game skips a word it can't read
                w.PedalAxis[p] = ax == "NONE" ? "none" : ax;
                w.PedalInv[p] = up.Contains("INV") && ax != "NONE";
            }
            var bw = new List<string>();
            if (prof != null)
                foreach (var kv in prof)
                    if (kv.Key.StartsWith("button ", StringComparison.Ordinal) && kv.Value != "")
                        bw.Add(kv.Key.Substring(7).Trim() + "=" + (kv.Value.Trim().ToLowerInvariant() == "none" ? "0" : kv.Value.Trim()));
            string env = (get("PS3_WHEEL_BUTTONS") ?? "").Trim();
            if (env != "") bw.Add(env);
            w.Buttons = string.Join(",", bw.ToArray());
            int dz;
            if (int.TryParse((get("PS3_WHEEL_PEDAL_DEADZONE") ?? "").Trim(), out dz)) w.DeadZone = Math.Max(0, Math.Min(30, dz));
            return w;
        }

        static string Val(Dictionary<string, string> d, string k) { string v; return d != null && d.TryGetValue(k, out v) ? v : ""; }

        // "RZinv", "rz inverted", "Slider", "none" -> "RZ", "S0", "NONE"; "" = not an axis
        public static string AxisWord(string s)
        {
            string v = Regex.Replace((s ?? "").ToUpperInvariant(), @"INVERTED|INVERT|INV|\s", "");
            if (v == "SLIDER" || v == "SLIDER0" || v == "SLIDER1") v = v == "SLIDER1" ? "S1" : "S0";
            if (v == "NONE") return "NONE";
            return Array.IndexOf(DInput.AxisNames, v) >= 0 ? v : "";
        }

        public string PedalsWords()
        {
            var parts = new List<string>();
            for (int p = 0; p < 3; p++)
            {
                if (PedalAxis[p] == "") continue;
                parts.Add(PedalWord[p] + "=" + (PedalAxis[p] == "none" ? "none" : PedalAxis[p] + (PedalInv[p] ? "inv" : "")));
            }
            return string.Join(",", parts.ToArray());
        }

        // Words like PS3_WHEEL_BUTTONS' with one set ("gear1", "5"; "" takes it out), the others as they were.
        public static string SetWord(string words, string name, string value)
        {
            var outw = new List<string>();
            bool done = false;
            foreach (string t in (words ?? "").Split(new[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries))
            {
                int eq = t.IndexOf('=');
                string k = eq > 0 ? t.Substring(0, eq).Trim().ToLowerInvariant() : t;
                if (k == name) { if (!done && value != "") outw.Add(name + "=" + value); done = true; continue; }
                outw.Add(t);
            }
            if (!done && value != "") outw.Add(name + "=" + value);
            return string.Join(",", outw.ToArray());
        }
        public static string GetWord(string words, string name)
        {
            string got = "";
            foreach (string t in (words ?? "").Split(new[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries))
            {
                int eq = t.IndexOf('=');
                if (eq > 0 && t.Substring(0, eq).Trim().ToLowerInvariant() == name) got = t.Substring(eq + 1).Trim();   // a later word wins
            }
            return got == "0" ? "" : got;
        }
    }

    // Where the game reads one pedal from, and how: the result of WheelMath.Resolve.
    class PedalRead
    {
        public DiDevice Dev;      // null: that device isn't connected (the pedal reads released)
        public int Axis = -1;     // -1: none
        public bool Inv, Named, Split, SplitBelow;
        public int SplitAt = 32768;
        public string Note = "";  // why the game leaves it out: "same" (the throttle's or brake's axis), "mid" (rests in the middle)
    }

    // ---- What the game makes of the switches: wheel_host_win.c's rules, ported ----------------------------------------
    static class WheelMath
    {
        static bool Matches(DiDevice d, string match)
        {
            if (d == null || string.IsNullOrEmpty(match)) return false;
            string m = match.Trim().ToLowerInvariant();
            return m != "" && (d.Name.ToLowerInvariant().Contains(m) || d.VidPid.Contains(m));
        }

        static bool On(string v) { v = (v ?? "").Trim().ToLowerInvariant(); return v == "1" || v == "on" || v == "yes"; }

        // The device the game takes as the wheel (read_settings, enum_cb), null = none. PS3_WHEEL off, or mouse, stick or
        // tilt steering: none.
        public static DiDevice GameWheel(List<DiDevice> devs, WheelSetup w, Func<string, string> get)
        {
            string mode = (w.Wheel ?? "").Trim().ToLowerInvariant();
            if (mode == "off" || mode == "0" || mode == "no" || mode == "virtual") return null;
            if (On(get("PS3_PAD_STEER")) || On(get("PS3_TILT_STEER")) || On(get("PS3_KEYS_STEER")) || On(get("PS3_MOUSE_STEER"))) return null;
            bool auto = mode == "" || mode == "auto" || mode == "1" || mode == "on" || mode == "list";
            string[] extra = { w.PedalsFrom, w.ButtonsFrom, w.PedalFrom[0], w.PedalFrom[1], w.PedalFrom[2], w.ShifterFrom };
            DiDevice best = null; int bestScore = 0;
            foreach (var d in devs)
            {
                bool isExtra = false;
                foreach (string x in extra) if (x.Trim().ToLowerInvariant() != "wheel" && Matches(d, x)) isExtra = true;
                if (isExtra && !d.FF && !(!auto && Matches(d, mode))) continue;
                int score = 0;
                if (!auto) score = Matches(d, mode) ? 10 : 0;
                else
                {
                    string n = d.Name.ToLowerInvariant();
                    if (d.Driving) score += 4;
                    if (d.FF) score += 1;
                    bool wheelWord = n.Contains("wheel") || n.Contains("driving") || n.Contains("racing") || n.Contains("base");
                    bool padWord = n.Contains("pad") || n.Contains("joystick") || n.Contains("controller") || n.Contains("vibration") || n.Contains("rumble") || n.Contains("stick");
                    if (d.FF && !d.Gamepad && (wheelWord || !padWord)) score += 3;
                    if (n.Contains("wheel") || n.Contains("driving force")) score += 3;
                    else if (n.Contains("racing")) score += 2;
                    if (score < 3) score = 0;
                }
                if (score > bestScore) { best = d; bestScore = score; }
            }
            return best;
        }

        // A device of its own the game finds for a setting: the first listed that matches, never the wheel itself.
        public static DiDevice Find(List<DiDevice> devs, string match, DiDevice wheel)
        {
            if (string.IsNullOrEmpty(match) || match.Trim().ToLowerInvariant() == "wheel") return null;
            foreach (var d in devs) if (d != wheel && Matches(d, match)) return d;
            return null;
        }

        // The pedals' default axes on the wheel itself, by model (map_model_defaults): throttle, brake, clutch.
        public static int[] ModelPedals(int vid, int pid)
        {
            int[] a = { 1, 5, 2 };                                           // Y, RZ, Z
            if (vid == 0x044F) { a[0] = 5; a[1] = 1; a[2] = 6; }             // Thrustmaster: RZ, Y, S0
            if (vid == 0x046D)
            {
                if (pid == 0xC262 || pid == 0xC26D || pid == 0xC26E) { a[1] = 2; a[2] = 5; }
                else if (pid == 0xC298) { a[1] = 5; a[2] = -1; }
                else if (pid == 0xC299 || pid == 0xC29A || pid == 0xC29B || pid == 0xC294) { a[1] = 2; a[2] = 5; }
            }
            return a;
        }

        static int AxisIndex(string s) { return Array.IndexOf(DInput.AxisNames, (s ?? "").ToUpperInvariant()); }

        static bool Separate(string match, DiDevice wheel) { return match != "" && match.Trim().ToLowerInvariant() != "wheel" && !Matches(wheel, match); }

        // Where pedal p is read from (pedal_src): 0..2 = its own device, 3 = the pedals' device, -1 = the wheel.
        public static int Source(WheelSetup w, int p, DiDevice wheel)
        {
            if (w.PedalFrom[p].Trim().ToLowerInvariant() == "wheel") return -1;
            if (Separate(w.PedalFrom[p], wheel)) return p;
            if (Separate(w.PedalsFrom, wheel)) return 3;
            return -1;
        }

        // Where the axes rest (the game: the first reading with an axis off the middle, wheel_host_win.c dev_poll).
        public static void TakeRest(DiDevice d)
        {
            bool fresh = false;
            for (int a = 0; a < 8; a++) if (d.Present[a] && d.Axis[a] != 32767 && d.Axis[a] != 32768) fresh = true;
            if (fresh) d.Rest = (int[])d.Axis.Clone();
        }

        // Every pedal as the game will read it with the devices connected now (build_map, pedals_settle,
        // pedals_map_device, pedals_settle_devices, pedals_decide).
        public static PedalRead[] Resolve(WheelSetup w, List<DiDevice> devs, DiDevice wheel)
        {
            var r = new PedalRead[3];
            var src = new int[3];
            var dev = new DiDevice[3];
            for (int p = 0; p < 3; p++)
            {
                r[p] = new PedalRead();
                src[p] = Source(w, p, wheel);
                dev[p] = src[p] < 0 ? wheel : Find(devs, src[p] == 3 ? w.PedalsFrom : w.PedalFrom[p], wheel);
                r[p].Dev = dev[p];
                r[p].Named = w.PedalAxis[p] != "";
                r[p].Inv = w.PedalInv[p];
            }
            // the wheel's own pedals: the model's axes, the named ones over them, an axis it hasn't left out
            int[] model = wheel != null ? ModelPedals(wheel.Vid, wheel.Pid) : new[] { 1, 5, 2 };
            for (int p = 0; p < 3; p++)
            {
                if (src[p] >= 0) continue;
                int a = r[p].Named ? (w.PedalAxis[p] == "none" ? -1 : AxisIndex(w.PedalAxis[p])) : model[p];
                if (a >= 0 && wheel != null && !wheel.Present[a]) a = -1;
                r[p].Axis = a;
            }
            // pedals_settle: an unnamed clutch on the throttle's or the brake's axis of the wheel goes
            if (src[2] < 0 && !r[2].Named && r[2].Axis >= 0)
                for (int p = 0; p < 2; p++)
                    if (src[p] < 0 && r[p].Axis == r[2].Axis) { r[2].Axis = -1; r[2].Note = "same"; break; }
            // devices of their own: by order on the pedals' device (an unnamed pedal whose axis by order a named pedal
            // took gets that pedal's axis by order, if no other pedal has it), the first axis on a pedal's own device
            foreach (int x in new[] { 3, 0, 1, 2 })
            {
                DiDevice d = null;
                var order = new[] { -1, -1, -1 };
                var present = new List<int>();
                int rank = 0;
                for (int p = 0; p < 3; p++)
                {
                    if (src[p] != x) continue;
                    d = dev[p];
                    if (d == null) { r[p].Axis = -1; continue; }
                    if (present.Count == 0) for (int a = 0; a < 8; a++) if (d.Present[a]) present.Add(a);
                    int k = x == 3 ? rank++ : 0;
                    order[p] = k < present.Count ? present[k] : -1;
                    r[p].Axis = r[p].Named ? (w.PedalAxis[p] == "none" ? -1 : AxisIndex(w.PedalAxis[p])) : order[p];
                }
                if (d == null) continue;
                for (int p = 0; p < 3; p++)
                {
                    if (src[p] != x || r[p].Named || r[p].Axis < 0) continue;
                    bool clash = false;
                    for (int q = 0; q < 3; q++) if (q != p && src[q] == x && r[q].Named && r[q].Axis == r[p].Axis) clash = true;
                    if (!clash) continue;
                    r[p].Axis = -1;
                    for (int q = 0; q < 3 && r[p].Axis < 0; q++)
                    {
                        if (src[q] != x || !r[q].Named || order[q] < 0) continue;
                        bool used = false;
                        for (int s = 0; s < 3; s++) if (s != p && src[s] == x && r[s].Axis == order[q]) used = true;
                        if (!used) r[p].Axis = order[q];
                    }
                }
                for (int p = 0; p < 3; p++) if (src[p] == x && r[p].Axis >= 0 && !d.Present[r[p].Axis]) r[p].Axis = -1;
            }
            // pedals_settle_devices: an unnamed clutch on the same controller and axis as the throttle or the brake goes
            if (!r[2].Named && r[2].Axis >= 0)
                for (int p = 0; p < 2; p++)
                    if (r[p].Axis == r[2].Axis && r[p].Dev != null && r[p].Dev == r[2].Dev) { r[2].Axis = -1; r[2].Note = "same"; break; }
            // pedals_decide: throttle and brake on one axis, or both resting in the middle: split where it rests
            int[] rt = r[0].Dev != null ? r[0].Dev.Rest : null;
            int sa = -1;
            if (rt != null && r[0].Dev == r[1].Dev)
            {
                int ta = r[0].Axis, ba = r[1].Axis;
                if (ta >= 0 && (ba == ta || (ba < 0 && Mid(rt, ta)))) sa = ta;
                else if (Mid(rt, ta) && Mid(rt, ba)) sa = (ta == 1 || ba == 1) ? 1 : ta;
                if (sa >= 0)
                {
                    bool swap = r[0].Inv != r[1].Inv;
                    for (int p = 0; p < 2; p++)
                    {
                        r[p].Axis = sa; r[p].Split = true;
                        r[p].SplitAt = Math.Abs(rt[sa] - 32768) <= 6554 ? rt[sa] : 32768;
                        r[p].SplitBelow = (p == 0) != swap;
                    }
                }
            }
            int[] rc = r[2].Dev != null ? r[2].Dev.Rest : null;
            if (Mid(rc, r[2].Axis) && !(r[2].Axis == sa && r[2].Dev == r[0].Dev)) { r[2].Axis = -1; r[2].Note = "mid"; }
            return r;
        }

        static bool Mid(int[] rest, int a) { return rest != null && a >= 0 && rest[a] >= 6554 && rest[a] <= 58981; }

        // One pedal's value as the game makes it (pedal()), 0 = released, 1 = all the way down.
        public static float Pedal(PedalRead r, int deadZonePct)
        {
            if (r == null || r.Dev == null || r.Axis < 0 || r.Dev.Rest == null || !r.Dev.Ok) return 0f;
            return PedalValue(r.Dev.Axis[r.Axis], r.Dev.Rest[r.Axis], r.Inv, r.Split, r.SplitAt, r.SplitBelow, deadZonePct);
        }

        public static float PedalValue(int v, int rest, bool inv, bool split, int splitAt, bool below, int deadZonePct)
        {
            float f;
            if (split)
            {
                f = below ? (float)(splitAt - v) / splitAt : (float)(v - splitAt) / (65535 - splitAt);
                float sdz = Math.Max(0.02f, deadZonePct / 100f);
                f = (f - sdz) / (1f - sdz);
                return Math.Max(0f, Math.Min(1f, f));
            }
            bool high = rest >= 6554;   // released at the top unless it rests at the bottom (the middle: the top, as the game)
            if (inv) high = !high;
            f = high ? (65535f - v) / 65535f : v / 65535f;
            float dz = deadZonePct / 100f;
            if (dz > 0f) f = (f - dz) / (1f - dz);
            return Math.Max(0f, Math.Min(1f, f));
        }

        public static float Steer(int v) { return (v - 32767.5f) / 32767.5f; }

        // A pedal pushed from rest to pressed: whether it needs "inv" for the game to read it released at rest.
        public static bool NeedsInv(int rest, int pressed)
        {
            bool high = rest >= 6554;          // the game's guess: released at the top, unless it rests at the bottom
            return high == (pressed > rest);   // released at the top must press down; released at the bottom, up
        }

        // Throttle and brake on one axis resting in the middle (combined pedals), one of them pushed from rest to pressed:
        // whether the throttle needs "inv" (the throttle is the side below the rest point unless it has "inv").
        public static bool ThrottleInvCombined(int p, int rest, int pressed)
        {
            bool below = pressed < rest;
            bool throttleBelow = p == 0 ? below : !below;
            return !throttleBelow;
        }

        public static bool RestsMid(int rest) { return rest >= 6554 && rest <= 58981; }

        // Of the axes that moved since base, the one that moved most past min (0..1 of the travel), else null.
        public static DiDevice Moved(List<DiDevice> devs, Dictionary<DiDevice, int[]> bases, float min, out int axis, out int from)
        {
            axis = -1; from = 0;
            DiDevice best = null; float most = min;
            foreach (var d in devs)
            {
                int[] b;
                if (!d.Ok || !bases.TryGetValue(d, out b) || b == null) continue;
                for (int a = 0; a < 8; a++)
                {
                    if (!d.Present[a]) continue;
                    float m = Math.Abs(d.Axis[a] - b[a]) / 65535f;
                    if (m > most) { most = m; best = d; axis = a; from = b[a]; }
                }
            }
            return best;
        }
    }
}
