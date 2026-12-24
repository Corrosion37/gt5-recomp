// GT5\controls: one wheel's or one controller's own buttons, axes and curves, as small text files the game's input layer reads when it starts
// (runtime libs\input\input_layer.c has the format: "key = value" lines, # comments). A line is changed on its own; every other line of the file
// stays as it is. Without a window.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;

namespace Gt5Launcher
{
    // What a file is for: "device = wheel 046d:c24f", or every wheel ("device = wheel").
    class ControlFor
    {
        public bool Wheel, Any = true; public int Vid, Pid; public string Name = "";
        public static ControlFor All(bool wheel) { return new ControlFor { Wheel = wheel }; }
        public static ControlFor One(bool wheel, int vid, int pid) { return new ControlFor { Wheel = wheel, Any = false, Vid = vid, Pid = pid }; }
        public bool Same(ControlFor o) { return o != null && Wheel == o.Wheel && Any == o.Any && (Any || (Vid == o.Vid && Pid == o.Pid)); }
        public string Words { get { return (Wheel ? "wheel" : "pad") + (Any ? "" : string.Format(" {0:x4}:{1:x4}", Vid, Pid)); } }
    }

    class ControlFiles
    {
        public readonly string Dir;
        readonly Devices dev;
        public Func<bool> May = delegate { return true; };         // false: pictures, nothing is written
        const string Mark = "# GT5 Recomp: made by the launcher. The game reads it when it starts.";
        public ControlFiles(string gt5, Devices d) { Dir = Path.Combine(gt5, "controls"); dev = d; }

        // The *.txt files in the order the game reads them (letters compared lower case): the first that fits counts.
        public List<string> All()
        {
            var l = new List<string>();
            try { if (Directory.Exists(Dir)) foreach (var f in Directory.GetFiles(Dir, "*.txt")) l.Add(Path.GetFileName(f)); } catch { }
            l.Sort(delegate (string a, string b)
            {
                int n = Math.Min(a.Length, b.Length);
                for (int i = 0; i < n; i++) { int d = char.ToLowerInvariant(a[i]) - char.ToLowerInvariant(b[i]); if (d != 0) return d; }
                return a.Length - b.Length;
            });
            return l;
        }
        public string Text(string file) { try { string p = Path.Combine(Dir, file); return file != "" && File.Exists(p) ? File.ReadAllText(p) : null; } catch { return null; } }
        public bool Write(string file, string text)
        {
            if (!May()) return true;
            try
            {
                string p = Path.Combine(Dir, file);
                if (text == null) { if (File.Exists(p)) File.Delete(p); return true; }
                Directory.CreateDirectory(Dir);
                Settings.WriteWhole(p, text);
                return true;
            }
            catch { return false; }
        }

        // The device line, as the game reads it (input_layer.c parse_device). null: not such a file, or the test wheel's.
        public static ControlFor Read(string text)
        {
            var c = new ControlFor(); int kind = -1; bool virt = false, found = false;
            foreach (string raw in (text ?? "").TrimStart('\uFEFF').Replace("\r", "").Split('\n'))
            {
                string line = raw; int h = line.IndexOf('#'); if (h >= 0) line = line.Substring(0, h);
                int eq = line.IndexOf('='); if (eq < 0) continue;
                string key = line.Substring(0, eq).Trim().ToLowerInvariant(), val = line.Substring(eq + 1).Trim();
                if (key == "name" && c.Name == "") { c.Name = val; continue; }
                if (key != "device" || found) continue;
                found = true;
                string[] w = val.ToLowerInvariant().Split(new[] { ' ', '\t', ',', '=', ':' }, StringSplitOptions.RemoveEmptyEntries);
                for (int i = 0; i < w.Length; i++)
                {
                    if (w[i] == "wheel") kind = 1;
                    else if (w[i] == "pad" || w[i] == "controller" || w[i] == "gamepad") kind = 0;
                    else if (w[i] == "virtual") virt = true;
                    else if (i + 1 < w.Length && Regex.IsMatch(w[i], "^[0-9a-f]{4}$") && Regex.IsMatch(w[i + 1], "^[0-9a-f]{4}$"))
                    { c.Vid = Convert.ToInt32(w[i], 16); c.Pid = Convert.ToInt32(w[i + 1], 16); c.Any = false; i++; }
                    else { kind = -1; break; }
                }
            }
            if (kind < 0 || virt) return null;
            c.Wheel = kind == 1;
            return c;
        }
        // The file for exactly that device ("": none), and the one the game takes for it: its own, else the one for every such device.
        public string Own(ControlFor d) { foreach (var f in All()) if (d.Same(Read(Text(f)))) return f; return ""; }
        public string Used(ControlFor d) { string f = Own(d); return f != "" || d.Any ? f : Own(ControlFor.All(d.Wheel)); }
        // The devices with a file of their own.
        public List<ControlFor> Saved(bool wheel)
        {
            var l = new List<ControlFor>();
            foreach (var f in All()) { var c = Read(Text(f)); if (c != null && c.Wheel == wheel && !c.Any && !l.Exists(c.Same)) l.Add(c); }
            return l;
        }
        string NewName(ControlFor d)
        {
            string stem = (d.Wheel ? "wheel" : "pad") + (d.Any ? "" : string.Format("-{0:x4}-{1:x4}", d.Vid, d.Pid)), f = stem + ".txt";
            for (int i = 2; File.Exists(Path.Combine(Dir, f)) && i < 100; i++) f = stem + "-" + i + ".txt";
            return f;
        }

        // -- its lines --
        // A line's name by the one way of writing it that is used here.
        public static string Key(string key)
        {
            string k = Regex.Replace((key ?? "").Trim().ToLowerInvariant(), @"\s+", " ");
            switch (k)
            {
                case "force feedback": return "ffb";
                case "rotation": return "range";
                case "ffb inverted": case "force feedback invert": return "ffb invert";
                case "vibration": return "rumble";
                case "steering": return "steer";
                case "curve steering": case "curve wheel": return "curve steer";
                case "curve lstick": case "curve leftstick": case "curve left_stick": return "curve left stick";
                case "curve rstick": case "curve rightstick": case "curve right_stick": return "curve right stick";
                case "curve l2": case "curve ltrigger": case "curve lefttrigger": case "curve left_trigger": return "curve left trigger";
                case "curve r2": case "curve rtrigger": case "curve righttrigger": case "curve right_trigger": return "curve right trigger";
            }
            return k;
        }
        public static Dictionary<string, string> Lines(string text)
        {
            var d = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (string raw in (text ?? "").TrimStart('\uFEFF').Replace("\r", "").Split('\n'))
            {
                string line = raw; int h = line.IndexOf('#'); if (h >= 0) line = line.Substring(0, h);
                int eq = line.IndexOf('='); if (eq < 0) continue;
                string k = Key(line.Substring(0, eq));
                if (k != "") d[k] = line.Substring(eq + 1).Trim();            // the game takes them one after the other: the last one counts
            }
            return d;
        }
        // The text with the line for key set to value ("": taken out), every other line as it was.
        public static string With(string text, string key, string value)
        {
            var l = new List<string>(); bool done = false;
            foreach (string raw in (text ?? "").Replace("\r", "").Split('\n'))
            {
                int h = raw.IndexOf('#'), eq = raw.IndexOf('=');
                if (eq > 0 && (h < 0 || eq < h) && Key(raw.Substring(0, eq).TrimStart('\uFEFF')) == key)
                {
                    if (!done && value != "") l.Add(key + " = " + value);
                    done = true; continue;
                }
                l.Add(raw);
            }
            while (l.Count > 0 && l[l.Count - 1] == "") l.RemoveAt(l.Count - 1);
            if (!done && value != "") l.Add(key + " = " + value);
            return string.Join("\n", l.ToArray()) + "\n";
        }
        // A device's file as it would begin: as the one for every such device, which it takes the place of.
        public string Begin(ControlFor d)
        {
            string any = d.Any ? null : Text(Own(ControlFor.All(d.Wheel)));
            string t = With(any ?? Mark + "\n", "device", d.Words);
            return d.Name != "" ? With(t, "name", Clean(d.Name)) : t;
        }
        static string Clean(string s) { return Regex.Replace(s ?? "", @"[\r\n#]", " ").Trim(); }
        // One line of the device's own file; without one it is made. A file made here that says nothing any more goes again.
        public bool Set(ControlFor d, string key, string value)
        {
            string f = Own(d), t = f != "" ? Text(f) : null;
            if (t == null && value == "" && !Lines(Text(Used(d))).ContainsKey(key)) return true;
            t = With(t ?? Begin(d), key, value);
            if (f == "") f = NewName(d);
            bool says = false;
            foreach (string k in Lines(t).Keys) if (k != "device" && k != "name") says = true;
            return Write(f, says || !t.StartsWith(Mark) || Own(ControlFor.All(d.Wheel)) != "" && !d.Any ? t : null);
        }

        // -- four settings a file can have a word in, which then counts over settings.bat's --
        static readonly string[][] Words =
        {
            new[] { "PS3_WHEEL_FFB", "ffb" }, new[] { "PS3_WHEEL_FFB_INVERT", "ffb invert" }, new[] { "PS3_WHEEL_RANGE", "range" }, new[] { "PAD_RUMBLE_STRENGTH", "rumble" },
        };
        static string[] Word(string key) { foreach (var w in Words) if (w[0] == key) return w; return null; }
        string FileOf(string[] w) { var d = dev.For(w[1] != "rumble"); return d == null ? Own(ControlFor.All(w[1] != "rumble")) : Used(d); }
        // What the file in use says for that setting; null: nothing, so settings.bat counts.
        public string Says(string key)
        {
            var w = Word(key); if (w == null) return null;
            string f = FileOf(w), v; if (f == "") return null;
            if (!Lines(Text(f)).TryGetValue(w[1], out v)) return null;
            v = v.Trim().TrimEnd('%').Trim().ToLowerInvariant();
            if (w[1] == "ffb invert") return v == "yes" || v == "on" || v == "1" ? "1" : "";
            int n; return int.TryParse(v, NumberStyles.Integer, CultureInfo.InvariantCulture, out n) ? n.ToString(CultureInfo.InvariantCulture) : null;
        }
        // The same setting changed: where it stands now. False: not in a file. "" takes the file's word out, so that settings.bat counts again.
        public bool Take(string key, string value)
        {
            if (Says(key) == null) return false;
            var w = Word(key); string f = FileOf(w);
            Write(f, With(Text(f), w[1], value != "" && w[1] == "ffb invert" ? "yes" : value));
            return value != "";
        }

        // -- to a friend and back --
        // A friend's file for the device its device line names; the one there before stays as <name>.bak. null: not such a file.
        public ControlFor Import(string path)
        {
            if (new FileInfo(path).Length > 64 * 1024) return null;
            string text = File.ReadAllText(path); var d = Read(text);
            if (d == null) return null;
            string to = Own(d);
            if (to != "" && string.Equals(Path.GetFullPath(Path.Combine(Dir, to)), Path.GetFullPath(path), StringComparison.OrdinalIgnoreCase)) return d;
            Directory.CreateDirectory(Dir);
            if (to != "") File.Copy(Path.Combine(Dir, to), Path.Combine(Dir, Path.GetFileNameWithoutExtension(to) + ".bak"), true); else to = NewName(d);
            File.Copy(path, Path.Combine(Dir, to), true);
            return d;
        }

        // -- curves: "deadzone 2 end 0 linearity 1 start 0 max 100" --
        public static double[] Curve(string line)
        {
            var v = new double[] { 0, 0, 1, 0, 100 };
            string[] w = (line ?? "").ToLowerInvariant().Split(new[] { ' ', '\t', ',', '=', ':' }, StringSplitOptions.RemoveEmptyEntries);
            for (int i = 0; i + 1 < w.Length; i += 2)
            {
                double x; if (!double.TryParse(w[i + 1], NumberStyles.Float, CultureInfo.InvariantCulture, out x)) continue;
                int k = w[i] == "deadzone" || w[i] == "dz" ? 0 : w[i] == "end" || w[i] == "outer" ? 1 : w[i] == "linearity" || w[i] == "lin" ? 2 : w[i] == "start" || w[i] == "anti" ? 3 : w[i] == "max" ? 4 : -1;
                if (k >= 0) v[k] = Math.Max(Least[k], Math.Min(Most[k], x));
            }
            return v;
        }
        public static readonly double[] Least = { 0, 0, 0.2, 0, 10 }, Most = { 50, 70, 5, 50, 100 }, Step = { 1, 1, 0.1, 1, 5 };
        static string Num(double v) { return v.ToString("0.##", CultureInfo.InvariantCulture); }
        public static string Curve(double[] v, bool pedal)
        {
            return "deadzone " + Num(v[0]) + " end " + Num(v[1]) + " linearity " + Num(v[2]) + (pedal ? "" : " start " + Num(v[3])) + " max " + Num(v[4]);
        }
        // What the game does without a curve: the pedals' dead zone (PS3_WHEEL_PEDAL_DEADZONE, 2 %), the sticks' (PAD_STICK_DEADZONE, 8 %, below 0 a
        // start instead, and PAD_STICK_RANGE); nothing for the wheel itself and the triggers.
        public static double[] CurveAsItIs(string axis, Func<string, string> get)
        {
            var v = new double[] { 0, 0, 1, 0, 100 }; double d;
            if (axis == "throttle" || axis == "brake" || axis == "clutch") v[0] = Number(get("PS3_WHEEL_PEDAL_DEADZONE"), out d) ? Math.Max(0, Math.Min(30, d)) : 2;
            else if (axis.EndsWith("stick"))
            {
                v[0] = 8;
                if (Number(get("PAD_STICK_DEADZONE"), out d)) { d = Math.Max(-30, Math.Min(30, d)); v[0] = Math.Max(0, d); v[3] = Math.Max(0, -d); }
                if (Number(get("PAD_STICK_RANGE"), out d) && d > 0) v[1] = 100 - Math.Max(30, Math.Min(100, d));
            }
            return v;
        }
        static bool Number(string s, out double d) { return double.TryParse((s ?? "").Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out d); }
        // The curve at a (0..1), as input_layer.c works it out. kind: "steer", "pedal", "stick".
        public static double At(string kind, double a, double[] c)
        {
            double dz = c[0] / 100, full = (100 - c[1]) / 100, lin = c[2], st = c[3] / 100, mx = c[4] / 100;
            if (kind == "pedal")
            {
                if (dz > 0) a = (a - dz) / (1 - dz);
                if (full > 0 && full < 1) a /= full;
                a = Math.Max(0, Math.Min(1, a));
                if (lin != 1 && a > 0) a = Math.Pow(a, lin);
                return a * mx;
            }
            if (st > 0 && dz <= 0) { if (a <= 0.01) a = 0; else if (a < 1) a = st + (1 - st) * (a - 0.01) / 0.99; }
            else if (dz > 0) a = a <= dz ? 0 : (a - dz) / (1 - dz);
            if (kind == "stick")
            {
                if (lin != 1 && a > 0 && a < 1) a = Math.Pow(a, lin);
                if (full > 0 && full < 1) a /= full;
                return Math.Min(1, a) * mx;
            }
            if (full > 0 && full < 1) a /= full;
            a = Math.Min(1, a);
            if (lin != 1 && a > 0) a = Math.Pow(a, lin);
            return a * mx;
        }
    }
}
