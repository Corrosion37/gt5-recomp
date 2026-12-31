// Mods > Create: sharper textures made from the game's own, liveries, and sets of mods. texpack.ps1 and add_esrgan.ps1 make the pictures,
// mod_profile.py keeps the sets.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using D = System.Drawing;

namespace Gt5Launcher
{
    // A pack of HD textures that GT5TexPack made before version 3 (the port up to v1.6.0: versions 1 and 2) turned cars black, or took away what mirrors in
    // them; one of any version before 4 (up to v1.6.1) put patches of shade on tracks' roads and lost rails and signs in the distance. It is put right by itself: "GT5TexPack mend" takes out what is wrong (the game shows its own texture there) and makes that again,
    // behind everything else. The tables of numbers go at once, also while the game runs: their names say enough, that takes a moment, and they
    // are what made cars black. Looking through the rest and making it again wait until the game isn't running. Nothing waits for it. Another job that changes the packs ends it;
    // it carries on a minute later, or the next time the launcher starts.
    class HdRepair
    {
        readonly string gt5, script; readonly Func<bool> busy; readonly Action<Action> later; readonly Action<int, Action> after; readonly Action<string> log;
        HelperProcess hp; bool looking, soon;
        public HdRepair(string gt5, Func<bool> busy, Action<Action> later, Action<int, Action> after, Action<string> log) { this.gt5 = gt5; script = gt5 == null ? "" : Path.Combine(gt5, "scripts", "texpack.ps1"); this.busy = busy; this.later = later; this.after = after; this.log = log; }
        public bool On { get { return hp != null; } }

        // Versions 1 (the port up to v1.5.0), 2 (v1.6.0) and 3 (v1.6.1, also what that put right). Any other name, or none: left alone.
        static readonly Regex Old = new Regex("^settings (?:scale [1-9][0-9]* .*|liveries) tool GT5TexPack [123]$");
        // Has a pack in use something to put right? Its pack.txt says which version made it, and what is still to be made again.
        public static bool Needed(string gt5)
        {
            string dir = Path.Combine(gt5, "textures", "replace");
            if (!Directory.Exists(dir)) return false;
            foreach (string pack in Directory.GetDirectories(dir))
            {
                string f = Path.Combine(pack, "pack.txt");
                if (!File.Exists(f)) continue;
                var open = new HashSet<string>(StringComparer.OrdinalIgnoreCase); string head = "";
                foreach (string l in File.ReadLines(f))
                    if (l.StartsWith("settings ", StringComparison.Ordinal)) head = l;
                    else if (l.StartsWith("again ", StringComparison.Ordinal)) open.Add(l.Substring(6).Trim());
                    else if (open.Count > 0 && (l.StartsWith("done ", StringComparison.Ordinal) || l.StartsWith("mine ", StringComparison.Ordinal)) && l.Length > 21) open.Remove(l.Substring(5, 16));
                if (Old.IsMatch(head) || open.Count > 0 && head.StartsWith("settings scale ", StringComparison.Ordinal) && head.EndsWith(" tool GT5TexPack 4", StringComparison.Ordinal)) return true;
            }
            return false;
        }

        public void Look()
        {
            if (gt5 == null || looking || hp != null) return;
            looking = true;
            ThreadPool.QueueUserWorkItem(delegate { bool yes = false; try { yes = Needed(gt5); } catch { } later(delegate { looking = false; if (yes) Start(); }); });
        }
        void Start()
        {
            if (hp != null) return;
            if (busy()) { Soon(); return; }
            var p = new HelperProcess();
            try { p.Start(script, new[] { "mend" }, gt5, null); } catch { return; }
            hp = p;
            var th = new Thread(delegate ()
            {
                string said = ""; bool over;
                do
                {
                    over = p.Ended;
                    foreach (var i in p.Take()) if (i.Kind == 0 && (i.Text.StartsWith("MENDED ") || i.Text.Contains(" are out of it") || i.Text.Contains(" were wrong ") || i.Text.StartsWith("Stopped"))) { said = i.Text; log("HD textures: " + said); }
                    if (!over) Thread.Sleep(250);
                } while (!over);
                later(delegate { p.Close(); if (hp == p) hp = null; });
            });
            th.IsBackground = true; th.Start();
        }
        // The packs' files are needed now.
        public void Stop()
        {
            var p = hp; if (p == null) return;
            hp = null; p.Stop();
            for (int i = 0; i < 40 && !p.Ended; i++) Thread.Sleep(50);
            Soon();
        }
        void Soon() { if (soon) return; soon = true; after(60000, delegate { soon = false; Look(); }); }
    }

    // The game saves the textures it shows while one drives (PS3_TEX_DUMP); a pack is made of those, twice or four times as large.
    static class HdTextures
    {
        public static void Open(Shell s)
        {
            var A = s.A; var S = A.S; var p = new RowList(); Layer l = null; string kept = S.Get("GT5_TEXPACK_SCALE"); int scale = kept == "4" ? 4 : 2; Btn make = null, remove = null; bool open = true;
            string[] whats = { "", "world", "cars", "standard" }, names = { T.Get("hdp.only.all"), T.Get("hdp.only.world"), T.Get("hdp.only.cars"), T.Get("hdp.only.std") };
            Row space = null; Pack est = null;
            Action count = null;
            var dump = new OnOff(S.Get("PS3_TEX_DUMP") == "1", T.Get("on"), T.Get("off")); dump.S.Changed += delegate (bool on) { S.Set("PS3_TEX_DUMP", on ? "1" : ""); A.Save(); };
            p.Add(T.Get("hd.collect"), null, dump);
            var what = new Drop(names, Math.Max(0, Array.IndexOf(whats, S.Get("GT5_TEXPACK_ONLY"))), ""); what.Changed += delegate (int i) { S.Set("GT5_TEXPACK_ONLY", whats[i]); A.Save(); count(); };
            p.Add(T.Get("m.textures"), null, what);
            var size = new Segments(new[] { "2x", "4x" }, scale == 4 ? 1 : 0); p.Add(T.Get("hd.size"), null, size);
            var way = new Segments(new[] { T.Get("hd.quick"), "Real-ESRGAN" }, S.Get("GT5_TEXPACK_UPSCALER") == "esrgan" && A.Mods.Esrgan ? 1 : 0);
            way.Changed += delegate (int i)
            {
                if (i == 0 || A.Mods.Esrgan) { S.Set("GT5_TEXPACK_UPSCALER", i == 1 ? "esrgan" : ""); A.Save(); return; }
                way.Chosen = 0;
                if (A.Free()) s.Ask("Real-ESRGAN", T.Get("hd.esrgan"), T.Get("b.install"), T.Get("b.cancel"), delegate { s.CloseAll(); GetEsrgan(A, null); }, null, T.Get("hd.folder"), delegate { string f = Files2.Folder(""); if (f != null) { s.CloseAll(); GetEsrgan(A, f); } });
            };
            p.Add(T.Get("hd.way"), null, way);
            var said = new Fact("..."); space = p.Add(T.Get("hd.space"), null, said);
            Action tell = delegate
            {
                if (est == null || !open) return;
                p.Children.Remove(space); int at = p.Children.Count - 1;
                p.Children.RemoveAt(at);
                space = p.Add(T.Get("hd.space"), null, new Fact(est.Count == 0 ? T.Get("hd.none") : Size(scale == 2 ? est.Disk2 : est.Disk4)));
                make.Active = est.Count > 0;
            };
            size.Changed += delegate (int i) { scale = i == 0 ? 2 : 4; S.Set("GT5_TEXPACK_SCALE", scale == 4 ? "4" : "2"); A.Save(); tell(); };
            count = delegate
            {
                string only = S.Get("GT5_TEXPACK_ONLY"); var ui = SynchronizationContext.Current; string gt5 = A.P.Gt5;
                if (A.Look || ui == null) { est = Pack.Of(gt5, only); tell(); return; }
                ThreadPool.QueueUserWorkItem(delegate { var e = Pack.Of(gt5, only); ui.Post(delegate { if (S.Get("GT5_TEXPACK_ONLY") == only) { est = e; tell(); } }, null); });
            };
            var line = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 22, 0, 0) };
            bool there = false; foreach (var k in A.Mods.Packs()) if (k.Key.StartsWith("HD pack x")) { there = true; if (kept == "" && k.Value && k.Key.EndsWith("4")) { size.Chosen = 1; scale = 4; } }
            if (there) { remove = new Btn(T.Get("b.remove"), Look2.Text, delegate { s.CloseAll(); A.Mods.TexPack("m.hd", null, "remove", "--hd"); }) { Height = 38, Margin = new Thickness(0, 0, 10, 0) }; line.Children.Add(remove); }
            make = new Btn(T.Get("b.make"), Look2.Main, delegate
            {
                if (!A.Free()) return;
                string only = S.Get("GT5_TEXPACK_ONLY"); s.CloseAll();
                A.Mods.TexPack("m.hd", null, "make", "--scale", scale.ToString(CultureInfo.InvariantCulture), "--only", only == "" ? "all" : only, "--upscaler", S.Get("GT5_TEXPACK_UPSCALER") == "esrgan" ? "esrgan" : "builtin");
            }) { Height = 38, Active = false };
            line.Children.Add(make);
            var d = new StackPanel(); d.Children.Add(p); d.Children.Add(line);
            count();
            l = s.Sheet2(T.Get("mk.hd"), new Scroll(d), 760, -520, delegate { open = false; });
        }
        public static string Size(double b)
        {
            if (b >= 1024.0 * 1024 * 1024) return (b / (1024.0 * 1024 * 1024)).ToString("0.0", CultureInfo.CurrentCulture) + " " + T.Get("unit.gb");
            return Math.Max(1, Math.Round(b / (1024.0 * 1024))).ToString("0", CultureInfo.CurrentCulture) + " " + T.Get("unit.mb");
        }
        static void GetEsrgan(Hub A, string folder)
        {
            var j = new HelperJob { TitleKey = "hd.job", Script = A.Script("add_esrgan.ps1"), Log = "add_esrgan" }; string dir = Path.Combine(A.P.Gt5, "deps", "esrgan");
            if (folder != null) { j.Args.Add("-Path"); j.Args.Add(folder); } else { j.WatchPath = dir; j.CleanOnStop = dir; }
            j.Args.Add("-NoPause");
            j.Explain = delegate (string l, bool worked) { return worked ? null : l.Contains("doesn't hold Real-ESRGAN") ? "hdp.esr.notit" : null; };
            j.Ended = delegate (bool ok) { if (ok) { A.S.Set("GT5_TEXPACK_UPSCALER", "esrgan"); A.Save(); } };
            A.Run(j);
        }

        // What a pack of the saved textures takes on the disk: the sums of GT5TexPack's PackMaker.Cost (BC1 half a byte for a point, BC3 one, a
        // PNG about two, a third more for the smaller levels; at most 4096 points wide).
        public class Pack
        {
            public int Count, New; public double Disk2, Disk4;
            static readonly Regex Name = new Regex(@"^([0-9A-Fa-f]{16})_(\d+)x(\d+)_([A-Za-z0-9]+)(_rect)?\.(dds|png)$", RegexOptions.IgnoreCase);
            public static Pack Of(string gt5, string only) { return Of(gt5, only, DateTime.MaxValue); }
            // New: how many of them were saved after that time.
            public static Pack Of(string gt5, string only, DateTime since)
            {
                var r = new Pack(); string dump = Path.Combine(gt5, "textures", "dump");
                try
                {
                    if (!Directory.Exists(dump)) return r;
                    var car = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase); var prem = new Dictionary<string, bool>(StringComparer.OrdinalIgnoreCase);
                    if (only == "cars" || only == "standard") Owners(gt5, Path.Combine(dump, "owners.txt"), car, prem);
                    foreach (var f in new DirectoryInfo(dump).EnumerateFiles())
                    {
                        var m = Name.Match(f.Name);
                        if (!m.Success || m.Groups[5].Success) continue;
                        int w = int.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture), h = int.Parse(m.Groups[3].Value, CultureInfo.InvariantCulture);
                        if (w < 16 && h < 16 || Math.Min(w, h) <= 8) continue;      // (nothing to gain, or a table of numbers: GT5TexPack leaves them)
                        bool dds = m.Groups[6].Value.Equals("dds", StringComparison.OrdinalIgnoreCase); string hash = m.Groups[1].Value, id;
                        if (only == "world" && !dds || only == "cars" && !(dds && car.ContainsKey(hash)) || only == "standard" && !(dds && car.TryGetValue(hash, out id) && !prem.ContainsKey(id))) continue;
                        double point = !dds ? 2 : m.Groups[4].Value.Equals("dxt1", StringComparison.OrdinalIgnoreCase) ? 0.5 * 4 / 3 : 4.0 / 3;
                        r.Count++; if (f.LastWriteTimeUtc > since) r.New++; r.Disk2 += point * Points(w, h, 2); r.Disk4 += point * Points(w, h, 4);
                    }
                }
                catch { }
                return r;
            }
            static double Points(int w, int h, int k) { while (k > 1 && (w * k > 4096 || h * k > 4096)) k /= 2; return (double)w * k * h * k; }
            // owners.txt (the game, while it saves: "T <hash> <car> <part>", "P <car>" a car with an interior) and the install's list of files.
            static void Owners(string gt5, string own, Dictionary<string, string> car, Dictionary<string, bool> prem)
            {
                foreach (string line in Lines(own))
                {
                    var t = line.Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                    if (t.Length >= 3 && t[0] == "T" && t[1].Length == 16) car[t[1]] = t[2]; else if (t.Length >= 2 && t[0] == "P") prem[t[1]] = true;
                }
                foreach (string name in new[] { "volume_found.txt", "volume_read.txt" })
                    foreach (string line in Lines(Path.Combine(gt5, "scratch", "shader_keys", name))) if (line.StartsWith("/car/interior/")) prem[line.Substring(14).Trim()] = true;
            }
            // The game keeps owners.txt open while it saves.
            static List<string> Lines(string f)
            {
                var l = new List<string>(); if (!File.Exists(f)) return l;
                using (var fs = new FileStream(f, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) using (var r = new StreamReader(fs, Encoding.UTF8, true)) { string x; while ((x = r.ReadLine()) != null) l.Add(x); }
                return l;
            }
        }
    }

    // A picture of the player's own in place of one of the game's textures (a menu's background, say): the saved texture's file name
    // (textures\dump) gives its hash and size; the picture is cut to that shape in the middle, made twice that size (a _rect texture: exactly
    // its size, as the game reads it by pixel) and saved as <hash>_mine.png in textures\replace\My pictures, a pack of its own under Mods.
    static class TexturePicture
    {
        public const string Pack = "My pictures";
        static readonly Regex Name = new Regex(@"^([0-9A-Fa-f]{16})_(\d+)x(\d+)_", RegexOptions.CultureInvariant);

        public static bool Parse(string fileName, out string hash, out int w, out int h, out bool rect)
        {
            hash = ""; w = h = 0; rect = false;
            Match m = Name.Match(fileName ?? "");
            if (!m.Success) return false;
            hash = m.Groups[1].Value;
            if (!int.TryParse(m.Groups[2].Value, out w) || !int.TryParse(m.Groups[3].Value, out h) || w < 1 || h < 1 || w > 8192 || h > 8192) return false;
            rect = Path.GetFileNameWithoutExtension(fileName).EndsWith("_rect", StringComparison.OrdinalIgnoreCase);
            return true;
        }

        // Upside down, as some of the game's own are stored.
        public static void Flip(string file)
        {
            byte[] b;
            using (var ms = new MemoryStream(File.ReadAllBytes(file))) using (var i = D.Image.FromStream(ms)) using (var o = new MemoryStream())
            { i.RotateFlip(D.RotateFlipType.RotateNoneFlipY); i.Save(o, D.Imaging.ImageFormat.Png); b = o.ToArray(); }
            File.WriteAllBytes(file, b);
        }

        // The file written, or null with the reason.
        public static string Make(string textureFile, string picture, string packDir, out string error)
        {
            error = "";
            string hash; int w, h; bool rect;
            if (!Parse(Path.GetFileName(textureFile), out hash, out w, out h, out rect)) { error = "name"; return null; }
            try
            {
                using (var ms = new MemoryStream(File.ReadAllBytes(picture)))
                using (var src = D.Image.FromStream(ms))
                {
                    int k = rect ? 1 : Math.Max(w, h) * 2 <= 4096 ? 2 : 1;
                    int tw = w * k, th = h * k;
                    double ta = (double)tw / th, sa = (double)src.Width / src.Height;
                    D.RectangleF from = sa > ta
                        ? new D.RectangleF((float)((src.Width - src.Height * ta) / 2), 0f, (float)(src.Height * ta), src.Height)
                        : new D.RectangleF(0f, (float)((src.Height - src.Width / ta) / 2), src.Width, (float)(src.Width / ta));
                    using (var bmp = new D.Bitmap(tw, th, D.Imaging.PixelFormat.Format32bppArgb))
                    {
                        using (var g = D.Graphics.FromImage(bmp))
                        using (var ia = new D.Imaging.ImageAttributes())
                        {
                            g.InterpolationMode = D.Drawing2D.InterpolationMode.HighQualityBicubic;
                            g.PixelOffsetMode = D.Drawing2D.PixelOffsetMode.HighQuality;
                            g.CompositingMode = D.Drawing2D.CompositingMode.SourceCopy;
                            ia.SetWrapMode(D.Drawing2D.WrapMode.TileFlipXY);   // no dark seam from beyond the picture's edge
                            g.DrawImage(src, new D.Rectangle(0, 0, tw, th), from.X, from.Y, from.Width, from.Height, D.GraphicsUnit.Pixel, ia);
                        }
                        Directory.CreateDirectory(packDir);
                        string outFile = Path.Combine(packDir, hash + "_mine.png");
                        bmp.Save(outFile, D.Imaging.ImageFormat.Png);
                        return outFile;
                    }
                }
            }
            catch (Exception e) { error = e.Message; return null; }
        }
    }
    // Which mods are on, kept under a name.
    static class ModSets
    {
        // mod_profile.py with the mods that are on now, as the launcher has them; "--" first, for a name that starts with "-".
        public static void Ask(Hub A, string[] args, Action<Dictionary<string, object>> ok)
        {
            var a = new List<string>(); if (args[0] == "use") a.Add("--no-settings");
            var on = A.Mods.On(); if (on.Count == 0) a.Add("--on="); foreach (string f in on) a.Add("--on=" + f);
            a.Add("--"); a.AddRange(args);
            string script = A.Script("mod_profile.py");
            if (A.Look) return;
            if (!ModTools.Ready(A.P, script)) { A.Say(T.Get("t.missing")); return; }
            a.Insert(0, "--json"); a.Insert(0, script);
            ModTools.Run(null, A.P, a, delegate (int code, string o, string e) { var r = ModTools.Json(o); if (code == 0 && ModTools.True(r, "ok")) ok(r); else A.Say(Js.Why(r, o, e)); });
        }
        public static void Open(Shell s)
        {
            var A = s.A; var p = new RowList(); bool open = true; Action read = null;
            Action<Dictionary<string, object>> show = delegate (Dictionary<string, object> r)
            {
                if (!open) return;
                p.Children.Clear(); var sets = ModTools.Rows(r, "profiles");
                if (sets.Count == 0) p.Children.Add(new Nothing(T.Get("ms.none"), null) { Margin = new Thickness(0, 110, 0, 0) });
                foreach (var x in sets)
                {
                    string name = ModTools.Str(x, "name"); var mods = new List<string>();
                    foreach (string f in Js.Strings(x, "on")) { var m = A.Mods.List().Find(delegate (ModInfo i) { return i.Folder.Equals(f, StringComparison.OrdinalIgnoreCase); }); mods.Add(m != null ? m.Name : f); }
                    var use = ModTools.True(x, "now") ? new Btn(T.Get("on"), Look2.Plain) { Active = false } : new Btn(T.Get("b.use"), Look2.Plain, delegate { Ask(A, new[] { "use", name }, delegate (Dictionary<string, object> q) { var sw = Js.Sub(q, "switches"); if (sw != null) A.Mods.SetAll(sw); read(); }); });
                    p.Add(name, string.Join(", ", mods.ToArray()), new WithMenu(new Buttons(use), delegate { return new[] { new Entry(T.Get("b.delete"), delegate { Ask(A, new[] { "delete", name }, delegate { read(); }); }) }; }));
                }
                s.Settle();
            };
            read = delegate { Ask(A, new[] { "list" }, show); };
            var f2 = new Field("", T.Get("ms.name"), 40);
            var save = new Btn(T.Get("b.save"), Look2.Plain, delegate { string n = f2.Box.Text.Trim(); if (n == "") { f2.Box.Focus(); return; } Ask(A, new[] { "save", n }, delegate { f2.Box.Text = ""; read(); }); }) { Height = 38, Margin = new Thickness(12, 0, 12, 0) };
            var top = new DockPanel { Margin = new Thickness(12, 0, 0, 14) }; DockPanel.SetDock(save, Dock.Right); top.Children.Add(save); top.Children.Add(f2);
            var d = new DockPanel(); DockPanel.SetDock(top, Dock.Top); d.Children.Add(top); d.Children.Add(new Scroll(p));
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_SETS_FILE"); if (!string.IsNullOrEmpty(test)) show(ModTools.Json(File.ReadAllText(test))); else if (A.Look) show(new Dictionary<string, object>());
            s.Sheet2(T.Get("mk.sets"), d, 760, 500, delegate { open = false; });
            read();
        }
    }
}
