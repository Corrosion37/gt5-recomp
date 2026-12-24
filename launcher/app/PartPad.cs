// The controller: which of its buttons is which of the PlayStation's, and the curves of its sticks and triggers. In a file of GT5\controls: one for
// every controller, or one for this model where the player has several.
using System;
using System.Collections.Generic;
using System.IO;
using System.Text.RegularExpressions;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    class PadPart
    {
        static readonly string[] All = { "cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2", "l3", "r3", "select", "start", "up", "down", "left", "right" };
        public Side Side { get { return side; } }
        readonly Hub A; readonly Shell s; readonly Side side; readonly Curves curves; readonly Btn export, reset;
        readonly List<ControlFor> devs = new List<ControlFor>(); int at;
        ControlFor Dev { get { return devs[at]; } }

        public static PadPart Open(Hub A) { return new PadPart(A); }
        PadPart(Hub a)
        {
            A = a; s = a.Shell;
            var one = A.Devices.For(false);
            devs.Add(ControlFor.All(false));
            var own = A.Controls.Saved(false); var here = A.Devices.Pads();
            if (here.Count > 1 || own.Count > 0) foreach (var l in new[] { here, own }) foreach (var d in l) if (!devs.Exists(d.Same)) devs.Add(d);
            // The connected one where it has a file of its own (the game takes that one), else the one for all of them.
            if (one != null) for (int i = 1; i < devs.Count; i++) if (devs[i].Same(one) && A.Controls.Own(one) != "") at = i;
            side = new Side(216, new Thickness(-14, 0, 28, 0), new Thickness(0, -4, 0, 0));
            side.Part("buttons", T.Get("kp.buttons")); side.Part("dpad", T.Get("wh.dpad")); side.Part("curves", T.Get("wh.curves"));
            var ax = new List<Curves.Axis>();
            foreach (var x in new[] { "left stick", "right stick", "left trigger", "right trigger" }) ax.Add(new Curves.Axis { Name = x, Kind = x.EndsWith("stick") ? "stick" : "pedal", Label = T.Get("pd." + x.Replace(" ", "")) });
            curves = new Curves(A, side, ax, delegate { return Dev; }, null);
            side.Top = delegate (string id) { return id == "curves" ? curves.Top() : null; };
            side.Fill = Fill;
            if (devs.Count > 1)
            {
                var names = new List<string>(); foreach (var d in devs) names.Add(d.Any ? T.Get("pd.all") : d.Name != "" ? d.Name : string.Format("{0:X4}:{1:X4}", d.Vid, d.Pid));
                var dr = new Drop(names.ToArray(), at, "") { Width = 188 }; dr.Changed += delegate (int i) { curves.Flush(); at = i; side.Open(side.At); };
                side.AtLeft(new Bar(dr) { Margin = new Thickness(14, 18, 0, 0) });
            }
            ControlShare.At(side, delegate { ControlShare.Import(A, null, delegate (ControlFor d) { side.Open(side.At); }); }, Export, Reset, out export, out reset);
            var box = new Grid(); box.Children.Add(side);
            s.Sheet2(T.Get("pd.title"), box, 1000, 620, curves.Flush);
            side.Open("buttons"); s.Put(side.Tab, s.ByKeys);
        }

        Dictionary<string, string> Lines() { return ControlFiles.Lines(A.Controls.Text(A.Controls.Used(Dev))); }
        void Fill(string part)
        {
            curves.Flush();
            var l = Lines(); bool any = A.Controls.Used(Dev) != ""; export.Visibility = reset.Visibility = any ? Visibility.Visible : Visibility.Collapsed;
            if (part == "curves") { curves.Rows(); return; }
            var names = new List<string>(); foreach (string b in All) names.Add(T.Get("kb.b." + b)); names.Add(T.Get("none"));
            foreach (string b in part == "dpad" ? new[] { "up", "down", "left", "right", "select", "start", "l3", "r3" } : new[] { "cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2" })
            {
                string id = b, v; bool has = l.TryGetValue("button " + b, out v); v = has ? v.ToLowerInvariant() : Taken(l, b) ? "none" : b;
                int i = v == "none" ? All.Length : Array.IndexOf(All, v);              // "cross/circle" and the like, written by hand: shown as it is
                var d = new Drop(names.ToArray(), i, v);
                d.Changed += delegate (int n) { Set(id, n == All.Length ? "none" : All[n]); };
                var r = side.Add(b, T.Get("kb.b." + b), null, d); r.Changed = has || v != b; r.Undo = delegate { Set(id, ""); };
            }
        }
        // A button that a line gave to another one leaves the one it had before (input_layer.c).
        static bool Taken(Dictionary<string, string> l, string b)
        {
            foreach (var kv in l) if (kv.Key.StartsWith("button ") && kv.Key != "button " + b) foreach (string w in kv.Value.ToLowerInvariant().Split('/', ' ', ',')) if (w == b) return true;
            return false;
        }
        void Set(string b, string v)
        {
            var l = Lines();
            // The two change places, so that no button is left without one and none does two things.
            string was; if (!l.TryGetValue("button " + b, out was)) was = Taken(l, b) ? "none" : b;
            string other = null;
            if (v != "none" && v != "") foreach (string o in All) { string ov; if (o != b && (l.TryGetValue("button " + o, out ov) ? ov.ToLowerInvariant() : Taken(l, o) ? "none" : o) == v) other = o; }
            bool ok = true;
            if (other != null) ok = A.Controls.Set(Dev, "button " + other, was == other ? "" : was);
            ok = ok && A.Controls.Set(Dev, "button " + b, v == b ? "" : v);
            if (v == b && Taken(Lines(), b)) ok = ok && A.Controls.Set(Dev, "button " + b, b);
            if (!ok) A.Say(T.Get("e.oops"));
            side.Again();
        }
        void Export() { curves.Flush(); ControlShare.Export(A, Dev.Name, A.Controls.Text(A.Controls.Used(Dev))); }
        void Reset()
        {
            curves.Flush();
            s.Ask(T.Get("pd.title"), T.Get("pd.resetask"), T.Get("b.reset"), T.Get("b.cancel"), delegate
            {
                string f = A.Controls.Used(Dev);
                if (f != "") { A.Controls.Write(Path.GetFileNameWithoutExtension(f) + ".bak", A.Controls.Text(f)); A.Controls.Write(f, null); }
                side.Open(side.At); s.Put(side.Tab, s.ByKeys);
            }, null);
        }
    }

    // A wheel's or a controller's file to a friend and back.
    static class ControlShare
    {
        static string Filter { get { return "GT5 (*.txt)|*.txt"; } }
        public static void At(Side side, Action import, Action export, Action reset, out Btn e, out Btn r)
        {
            var p = new StackPanel { Margin = new Thickness(6, 18, 0, 0), HorizontalAlignment = HorizontalAlignment.Left };
            p.Children.Add(new Btn(T.Get("b.import"), Look2.Text, import) { HorizontalAlignment = HorizontalAlignment.Left });
            p.Children.Add(e = new Btn(T.Get("b.export"), Look2.Text, export) { HorizontalAlignment = HorizontalAlignment.Left });
            p.Children.Add(r = new Btn(T.Get("b.reset"), Look2.Text, reset) { HorizontalAlignment = HorizontalAlignment.Left });
            side.AtLeft(p);
        }
        public static void Export(Hub A, string name, string text)
        {
            if (A.Look || text == null) return;
            string to = Files2.Save(Filter, ("GT5 " + Regex.Replace(name, @"[^\w\- ]", "").Trim()).Trim() + ".txt");
            if (to == null) return;
            try { File.WriteAllText(to, text, new System.Text.UTF8Encoding(false)); } catch { A.Say(T.Get("e.oops")); }
        }
        // had: something of the player's would no longer count; asked first.
        public static void Import(Hub A, Func<ControlFor, bool> had, Action<ControlFor> done)
        {
            if (A.Look) return;
            string from = Files2.One(Filter); if (from == null) return;
            ControlFor d = null;
            try { if (new FileInfo(from).Length <= 64 * 1024) d = ControlFiles.Read(File.ReadAllText(from)); } catch { }
            if (d == null) { A.Say(T.Get("wh.notfile")); return; }
            Action take = delegate { try { A.Controls.Import(from); done(d); A.Say(T.Get("wh.imported")); } catch { A.Say(T.Get("e.oops")); } };
            if (A.Controls.Own(d) != "" || (had != null && had(d))) A.Shell.Ask(T.Get("b.import"), T.Get("wh.importask"), T.Get("wh.replace"), T.Get("b.cancel"), take, null); else take();
        }
    }
}
