// The cars of the game by name, with all that is known of them, for every window that picks one. The game writes the lists out of the player's
// own disc (GT5\mods\car_facts.txt, car_specs.txt, car_labels.txt, car_codes.txt and pictures.pak): beside its first start, or right here,
// without a window, when a window of the launcher needs them before that (CarsPass).
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Threading;

namespace Gt5Launcher
{
    class Car
    {
        public string Label = "", Model = "", Name = "", Full = "", Maker = "", Sound = "", Drive = "", Size = "", Cylinders = "", Breath = "";
        public double Ps, Kgfm, Rpm, Kg; public int Code, Year, Level, Price;
        public double[] At, Torque;                  // the engine's curve: rpm, kgfm
        // Horsepower for each ton: what decides who is faster.
        public double Strength { get { return Ps > 0 && Kg > 0 ? Ps * 1000 / Kg : 0; } }
        // "V8 · 5,461 cc · Turbo"
        public string Engine
        {
            get
            {
                var l = new List<string>();
                if (Cylinders != "") l.Add(Cylinders.StartsWith("Rot", StringComparison.Ordinal) ? T.Get("cf.rotary") : Cylinders.StartsWith("Boxer", StringComparison.Ordinal) ? string.Format(T.Get("cf.flat"), Cylinders.Substring(5)) : Cylinders.StartsWith("L", StringComparison.Ordinal) ? "I" + Cylinders.Substring(1) : Cylinders);
                if (Size != "") l.Add(Size.Replace("cc", " cc").Replace("x", " × "));
                if (Breath == "TURBO") l.Add(T.Get("cf.turbo")); else if (Breath == "SuperCharger") l.Add(T.Get("cf.super"));
                return string.Join("  ·  ", l.ToArray());
            }
        }
    }

    class Cars
    {
        readonly Hub A;
        List<Car> list; Dictionary<string, Car> by = new Dictionary<string, Car>(StringComparer.Ordinal); string sig, asked;
        public event Action Changed = delegate { };
        public readonly CarsPass Pass;
        public Cars(Hub a) { A = a; Pass = new CarsPass(a); Pass.Over += delegate { List(); Changed(); }; }
        string File1(string name) { return Path.Combine(A.P.Mods, name); }
        string Sig() { string s = ""; foreach (string n in new[] { "car_facts.txt", "car_specs.txt", "car_labels.txt", "car_codes.txt" }) s += File.Exists(File1(n)) ? File.GetLastWriteTimeUtc(File1(n)).Ticks + "|" : "|"; return s; }

        public List<Car> List()
        {
            string s = Sig();
            if (list != null && s == sig) return list;
            sig = s; list = new List<Car>(); by.Clear();
            foreach (string l in Lines("car_facts.txt"))
            {
                var c = l.Split('\t'); if (c.Length < 18) continue;
                var x = new Car { Label = c[0], Code = Whole(c[1]), Full = c[2], Name = c[3], Maker = c[4], Year = Whole(c[5]), Level = Whole(c[6]), Price = Whole(c[7]), Ps = Num(c[8]), Kgfm = Num(c[9]), Rpm = Num(c[10]), Kg = Num(c[11]), Drive = c[12], Sound = c[13], Size = c[14], Cylinders = c[15], Breath = c[17] };
                if (c.Length > 18 && c[18].Length > 0)
                {
                    string[] q = c[18].Split(' '); x.At = new double[q.Length]; x.Torque = new double[q.Length];
                    for (int i = 0; i < q.Length; i++) { string[] v = q[i].Split(':'); if (v.Length == 2) { x.At[i] = Num(v[0]); x.Torque[i] = Num(v[1]) / 100; } }
                }
                if (c.Length > 19) x.Model = c[19].Trim();
                Take(x);
            }
            foreach (string l in Lines("car_specs.txt"))
            {
                var c = l.Split('\t'); if (c.Length < 7) continue;
                Take(new Car { Label = c[0], Ps = Num(c[1]), Kgfm = Num(c[2]), Rpm = Num(c[3]), Kg = Num(c[4]), Sound = c[5], Drive = c[6] == "?" ? "" : c[6] });
            }
            if (list.Count == 0) foreach (string l in Lines("car_labels.txt")) Take(new Car { Label = l.Trim() });
            Sort();
            return list;
        }
        void Take(Car c) { if (c.Label == "" || c.Label.EndsWith("_color_sample", StringComparison.Ordinal) || by.ContainsKey(c.Label)) return;      // (the game's own colour charts are no cars)
            if (c.Name == "") c.Name = Nice(c.Label); if (c.Full == "") c.Full = c.Name; list.Add(c); by[c.Label] = c; }
        void Sort() { list.Sort(ByName); }
        // By name, a year before the name left aside ("2010 Carl Edwards #99 ..." stands among the C).
        public static int ByName(Car a, Car b) { int n = string.Compare(Key(a), Key(b), StringComparison.CurrentCultureIgnoreCase); return n != 0 ? n : string.CompareOrdinal(a.Label, b.Label); }
        static string Key(Car c) { return System.Text.RegularExpressions.Regex.Replace(c.Full, "^(19|20)[0-9][0-9] ", ""); }
        List<string> Lines(string name)
        {
            var l = new List<string>();
            try { if (File.Exists(File1(name))) foreach (string x in File.ReadAllLines(File1(name))) if (x.Trim() != "" && !x.StartsWith("#")) l.Add(x); } catch { }
            return l;
        }
        static int Whole(string s) { int v; return int.TryParse(s, NumberStyles.None, CultureInfo.InvariantCulture, out v) ? v : 0; }
        static double Num(string s) { double v; return double.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out v) ? v : 0; }
        public Car Of(string label) { List(); Car c; return label != null && by.TryGetValue(label, out c) ? c : null; }
        // The car whose files have this number. A model can be in the game as several cars (another country's name): the first of them.
        public Car OfModel(string number) { if (!string.IsNullOrEmpty(number)) foreach (var c in List()) if (c.Model == number) return c; return null; }
        public string Name(string label) { var c = Of(label); return c != null ? c.Full : Nice(label); }
        // The label of a car the save knows by its number; null: not known yet.
        public string LabelOf(int code) { var c = By(code); return c == null ? null : c.Label; }
        public Car By(int code) { foreach (var c in List()) if (c.Code == code && code > 0) return c; return null; }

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

        // The lists are there, with every name.
        public bool Whole1 { get { return File.Exists(File1("car_facts.txt")) && File.Exists(File1("car_codes.txt")) && File.Exists(File1("pictures.pak")); } }
        // A window that needs the cars opens: what isn't there yet is read from the disc now.
        public void Want()
        {
            List();
            if (!Whole1) Pass.Start();
            if (File.Exists(File1("car_facts.txt"))) return;                      // (an older game's lists: the names come from the save)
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
                    if (name != "" && by.TryGetValue(ModTools.Str(r, "label"), out c)) { c.Name = name; c.Maker = ModTools.Str(r, "maker"); c.Full = name.StartsWith(c.Maker, StringComparison.OrdinalIgnoreCase) ? name : c.Maker + " " + name; any = true; }
                }
                if (any) { Sort(); Changed(); }
            });
        }

        public static Line LineOf(Car c) { return new Line { Id = c.Label, Car = c.Label, Name = c.Name, More = c.Maker, Tag = c, Find = c.Name + " " + c.Maker + " " + c.Label.Replace('_', ' ') }; }
        // Said where the cars would be until they are there: how far the reading is, or, where it can't be done here, that a start of the game does it.
        public FrameworkElement None(Shell s) { return None(s, null); }
        // again: opens the window once more when the cars are there.
        public FrameworkElement None(Shell s, Action again)
        {
            Want();
            if (Pass.On || A.Look && Pass.Pose >= 0) return new CarsComing(this, s, again);
            return new Nothing(T.Get("car.none"), new Btn(T.Get("play"), Look2.Main, delegate { s.CloseAll(); s.Go("play"); A.Game.Play(); }), "empty");
        }
        // One car out of all of them.
        public void Pick(Shell s, string title, Action<Car> pick) { CarBook.Open(s, title, null, pick); }
    }

    // gt5.exe without a window or a sound: it writes the lists of the cars and the pictures out of the player's own disc and ends (GT5\src\
    // gt5_volread.cpp, GT5_LISTS=1). The player's save isn't opened by it. PLAY ends it at once.
    class CarsPass
    {
        readonly Hub A; Process pr; bool tried; DispatcherTimer look;
        public double Part = -1; public double Pose = -1;             // Pose: for the pictures of the windows
        public event Action Moved = delegate { }, Over = delegate { };
        public CarsPass(Hub a) { A = a; }
        public bool On { get { return pr != null || look != null; } }
        public int Child { get { return kid; } }                     // the game's own process, started below: -1 none
        volatile int kid = -1;

        public void Start()
        {
            if (A.Look || On) return;
            if (A.Game.Running() != null) { Wait(); return; }           // the game that runs writes them itself
            if (tried || A.Busy || A.Game.State != GameState.Idle || !File.Exists(A.P.Exe) || !File.Exists(A.P.Elf) || !File.Exists(A.P.Vol)) return;
            tried = true; Part = 0;
            try
            {
                Directory.CreateDirectory(A.P.Logs); string g = A.P.Gt5;
                var psi = new ProcessStartInfo(A.P.Exe, "--collect-shaders") { WorkingDirectory = g, UseShellExecute = false, CreateNoWindow = true, WindowStyle = ProcessWindowStyle.Hidden, RedirectStandardOutput = true, RedirectStandardError = true };
                var e = psi.EnvironmentVariables;
                e["GT5_LISTS"] = "1"; e["PS3_VFS_ROOT"] = Path.Combine(g, "vfs"); e["PS3_HDD0_ROOT"] = Path.Combine(g, "hdd0"); e["PS3_HDD1_ROOT"] = Path.Combine(g, "hdd1"); e["PS3_DEV_FLASH"] = Path.Combine(g, "dev_flash");
                e["PS3_TITLE"] = "Gran Turismo 5"; e["PS3_VERBOSE"] = "0"; e["SPU_DMA_REPEAT_SECS"] = "100000"; e["SPURS_EXTRA_SPUS"] = "2"; e["GCM_PARK_GRACE_MS"] = "600000"; e["PS3_EDAT_STRICT"] = "1";
                var p = new Process { StartInfo = psi, EnableRaisingEvents = true };
                p.OutputDataReceived += delegate (object s, DataReceivedEventArgs d)
                {
                    var c = (d.Data ?? "").Split(' '); double n, of;
                    if (c.Length == 3 && c[0] == "GT5_FILES" && double.TryParse(c[1], NumberStyles.Float, CultureInfo.InvariantCulture, out n) && double.TryParse(c[2], NumberStyles.Float, CultureInfo.InvariantCulture, out of) && of > 0) A.Later(delegate { if (pr == p) { Part = Math.Min(1, n / of); Moved(); } });
                };
                p.Exited += delegate { A.Later(delegate { if (pr != p) return; pr = null; kid = -1; Part = -1; Over(); Moved(); }); };
                p.Start(); pr = p; kid = p.Id; string log = Path.Combine(A.P.Logs, "cars.log");
                ThreadPool.QueueUserWorkItem(delegate { try { using (var f = File.Create(log)) p.StandardError.BaseStream.CopyTo(f); } catch { } });
                try { p.PriorityClass = ProcessPriorityClass.BelowNormal; } catch { }
                p.BeginOutputReadLine();
                ProblemReport.Log(A.P, "cars: the lists of the game's cars are being made");
            }
            catch { pr = null; kid = -1; Part = -1; }
        }
        void Wait()
        {
            look = new DispatcherTimer { Interval = TimeSpan.FromSeconds(2) }; int n = 0;
            look.Tick += delegate
            {
                if (!A.Cars.Whole1 && ++n < 60 && A.Game.Running() != null) return;
                look.Stop(); look = null; Over(); Moved();
            };
            look.Start();
        }
        // The game is about to start, or the launcher closes.
        public void Stop()
        {
            var p = pr; pr = null; if (p == null) return; kid = -1;
            tried = false; Part = -1;
            try { if (!p.HasExited) { var k = new ProcessStartInfo("taskkill.exe", "/T /F /PID " + p.Id) { CreateNoWindow = true, UseShellExecute = false }; Process.Start(k).WaitForExit(5000); p.WaitForExit(5000); } } catch { }
        }
    }
}
