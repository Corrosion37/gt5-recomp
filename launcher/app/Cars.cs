// The cars of the game by name, for every window that picks one. The game writes the lists itself (GT5\mods\car_labels.txt, car_specs.txt,
// car_codes.txt; GT5_CAR_LIST=1 has it do so at its next start), the names come with race_maker.py cars.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    class Car { public string Label = "", Name = "", Maker = "", Sound = "", Drive = ""; public double Ps, Kgfm, Rpm, Kg; }

    class Cars
    {
        readonly Hub A;
        List<Car> list; Dictionary<string, Car> by = new Dictionary<string, Car>(StringComparer.Ordinal); string sig, asked;
        public event Action Changed = delegate { };
        public Cars(Hub a) { A = a; }
        string File1(string name) { return Path.Combine(A.P.Mods, name); }
        string Sig() { string s = ""; foreach (string n in new[] { "car_specs.txt", "car_labels.txt", "car_codes.txt" }) s += File.Exists(File1(n)) ? File.GetLastWriteTimeUtc(File1(n)).Ticks + "|" : "|"; return s; }

        public List<Car> List()
        {
            string s = Sig();
            if (list != null && s == sig) return list;
            sig = s; list = new List<Car>(); by.Clear();
            foreach (string l in Lines("car_specs.txt"))
            {
                var c = l.Split('\t'); if (c.Length < 7) continue;
                Take(new Car { Label = c[0], Ps = Num(c[1]), Kgfm = Num(c[2]), Rpm = Num(c[3]), Kg = Num(c[4]), Sound = c[5], Drive = c[6] == "?" ? "" : c[6] });
            }
            if (list.Count == 0) foreach (string l in Lines("car_labels.txt")) Take(new Car { Label = l.Trim() });
            Sort();
            return list;
        }
        void Take(Car c) { if (c.Label == "" || by.ContainsKey(c.Label)) return; c.Name = Nice(c.Label); list.Add(c); by[c.Label] = c; }
        void Sort() { list.Sort(delegate (Car a, Car b) { int n = string.Compare(a.Name, b.Name, StringComparison.CurrentCultureIgnoreCase); return n != 0 ? n : string.CompareOrdinal(a.Label, b.Label); }); }
        List<string> Lines(string name)
        {
            var l = new List<string>();
            try { if (File.Exists(File1(name))) foreach (string x in File.ReadAllLines(File1(name))) if (x.Trim() != "" && !x.StartsWith("#")) l.Add(x); } catch { }
            return l;
        }
        static double Num(string s) { double v; return double.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out v) ? v : 0; }
        public Car Of(string label) { List(); Car c; return label != null && by.TryGetValue(label, out c) ? c : null; }
        public string Name(string label) { var c = Of(label); return c != null ? c.Name : Nice(label); }

        // "_500_f_68" -> "500 F '68", for as long as the game's own name isn't known.
        public static string Nice(string label)
        {
            var w = new List<string>((label ?? "").Split(new[] { '_' }, StringSplitOptions.RemoveEmptyEntries));
            if (w.Count > 1 && w[w.Count - 1] == "xx") w.RemoveAt(w.Count - 1);
            var b = new StringBuilder();
            for (int i = 0; i < w.Count; i++)
            {
                string x = w[i];
                if (i == w.Count - 1 && i > 0 && Regex.IsMatch(x, @"^\d\d$")) x = "'" + x;
                else x = x.Length <= 3 || Regex.IsMatch(x, @"\d") ? x.ToUpperInvariant() : char.ToUpperInvariant(x[0]) + x.Substring(1);
                b.Append(i == 0 ? "" : " ").Append(x);
            }
            return b.Length == 0 ? label ?? "" : b.ToString();
        }

        // A window that needs the cars opens: the game's own names are looked up, and a list that isn't there yet comes with the game's next start.
        public void Want()
        {
            List();
            if (!File.Exists(File1("car_specs.txt")) || !File.Exists(File1("car_codes.txt"))) { if (A.S.Get("GT5_CAR_LIST") != "1") { A.S.Set("GT5_CAR_LIST", "1"); A.Save(); } }
            string script = A.Script("race_maker.py");
            if (A.Look || asked == sig || !File.Exists(File1("car_codes.txt")) || !ModTools.Ready(A.P, script)) return;
            asked = sig; string of = sig;
            ModTools.Run(null, A.P, new List<string> { script, "cars", "--json" }, delegate (int code, string o, string e)
            {
                if (of != Sig()) return;
                List(); bool any = false;
                foreach (var r in ModTools.Rows(ModTools.Json(o), "cars"))
                {
                    Car c; string name = ModTools.Str(r, "name");
                    if (name != "" && by.TryGetValue(ModTools.Str(r, "label"), out c)) { c.Name = name; c.Maker = ModTools.Str(r, "maker"); any = true; }
                }
                if (any) { Sort(); Changed(); }
            });
        }

        public static Line LineOf(Car c) { return new Line { Id = c.Label, Name = c.Name, More = c.Maker, Tag = c, Find = c.Name + " " + c.Maker + " " + c.Label.Replace('_', ' ') }; }
        // Said where the cars would be, until the game has written them.
        public FrameworkElement None(Shell s)
        {
            return new Nothing(T.Get("car.none"), new Btn(T.Get("play"), Look2.Main, delegate { s.CloseAll(); s.Go("play"); A.Game.Play(); }));
        }
        // One car out of all of them.
        public void Pick(Shell s, string title, Action<Car> pick)
        {
            Want(); Layer l = null;
            if (List().Count == 0) { s.Sheet2(title, None(s), 1000, 600, null); return; }
            var t = new Table(); Action fill = delegate { var x = new List<Line>(); foreach (var c in List()) x.Add(LineOf(c)); t.List.Set(x); };
            fill(); Changed += fill;
            t.List.Pick += delegate (Line x) { s.Close(l); pick((Car)x.Tag); };
            l = s.Sheet2(title, t, 1000, 600, delegate { Changed -= fill; });
        }
    }
}
