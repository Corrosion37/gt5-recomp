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
    // The game saves the textures it shows while one drives (PS3_TEX_DUMP); a pack is made of those, twice or four times as large.
    static class HdTextures
    {
        public static void Open(Shell s)
        {
            var A = s.A; var S = A.S; var p = new RowList(); Layer l = null; int scale = 2; Btn make = null, remove = null; bool open = true;
            string[] whats = { "", "world", "cars", "standard" }, names = { T.Get("hdp.only.all"), T.Get("hdp.only.world"), T.Get("hdp.only.cars"), T.Get("hdp.only.std") };
            Row space = null; Pack est = null;
            Action count = null;
            var dump = new OnOff(S.Get("PS3_TEX_DUMP") == "1", T.Get("on"), T.Get("off")); dump.S.Changed += delegate (bool on) { S.Set("PS3_TEX_DUMP", on ? "1" : ""); A.Save(); };
            p.Add(T.Get("hd.collect"), null, dump);
            var what = new Drop(names, Math.Max(0, Array.IndexOf(whats, S.Get("GT5_TEXPACK_ONLY"))), ""); what.Changed += delegate (int i) { S.Set("GT5_TEXPACK_ONLY", whats[i]); A.Save(); count(); };
            p.Add(T.Get("m.textures"), null, what);
            var size = new Segments(new[] { "2x", "4x" }, 0); p.Add(T.Get("hd.size"), null, size);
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
            size.Changed += delegate (int i) { scale = i == 0 ? 2 : 4; tell(); };
            count = delegate
            {
                string only = S.Get("GT5_TEXPACK_ONLY"); var ui = SynchronizationContext.Current; string gt5 = A.P.Gt5;
                if (A.Look || ui == null) { est = Pack.Of(gt5, only); tell(); return; }
                ThreadPool.QueueUserWorkItem(delegate { var e = Pack.Of(gt5, only); ui.Post(delegate { if (S.Get("GT5_TEXPACK_ONLY") == only) { est = e; tell(); } }, null); });
            };
            var line = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 22, 0, 0) };
            bool there = false; foreach (var k in A.Mods.Packs()) if (k.Key.StartsWith("HD pack x")) there = true;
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
        static string Size(double b)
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
            public int Count; public double Disk2, Disk4;
            static readonly Regex Name = new Regex(@"^([0-9A-Fa-f]{16})_(\d+)x(\d+)_([A-Za-z0-9]+)(_rect)?\.(dds|png)$", RegexOptions.IgnoreCase);
            public static Pack Of(string gt5, string only)
            {
                var r = new Pack(); string dump = Path.Combine(gt5, "textures", "dump");
                try
                {
                    if (!Directory.Exists(dump)) return r;
                    var car = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase); var prem = new Dictionary<string, bool>(StringComparer.OrdinalIgnoreCase);
                    if (only == "cars" || only == "standard") Owners(gt5, Path.Combine(dump, "owners.txt"), car, prem);
                    foreach (var f in Directory.EnumerateFiles(dump))
                    {
                        var m = Name.Match(Path.GetFileName(f));
                        if (!m.Success || m.Groups[5].Success) continue;
                        int w = int.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture), h = int.Parse(m.Groups[3].Value, CultureInfo.InvariantCulture);
                        if (w < 16 && h < 16) continue;
                        bool dds = m.Groups[6].Value.Equals("dds", StringComparison.OrdinalIgnoreCase); string hash = m.Groups[1].Value, id;
                        if (only == "world" && !dds || only == "cars" && !(dds && car.ContainsKey(hash)) || only == "standard" && !(dds && car.TryGetValue(hash, out id) && !prem.ContainsKey(id))) continue;
                        double point = !dds ? 2 : m.Groups[4].Value.Equals("dxt1", StringComparison.OrdinalIgnoreCase) ? 0.5 * 4 / 3 : 4.0 / 3;
                        r.Count++; r.Disk2 += point * Points(w, h, 2); r.Disk4 += point * Points(w, h, 4);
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
    static class OwnPictures
    {
        static string Dir(Hub A) { return Path.Combine(A.P.Gt5, "textures", "replace", TexturePicture.Pack); }
        public static void Open(Shell s)
        {
            var A = s.A; var p = new RowList(); Action read = null;
            read = delegate
            {
                p.Children.Clear(); var files = new List<string>();
                try { if (Directory.Exists(Dir(A))) files.AddRange(Directory.GetFiles(Dir(A), "*_mine.png")); } catch { }
                files.Sort(delegate (string a, string b) { return File.GetLastWriteTime(b).CompareTo(File.GetLastWriteTime(a)); });
                foreach (string x in files)
                {
                    string f = x;
                    p.Add(Path.GetFileName(f).Replace("_mine.png", ""), null, new WithMenu(new Buttons(new Btn(T.Get("b.open"), Look2.Plain, delegate { Hub.Open(f); })), delegate
                    {
                        return new[] {
                            new Entry(T.Get("op.flip"), delegate { if (!A.Look || A.Writes) try { TexturePicture.Flip(f); A.Say(T.Get("op.flipped")); } catch { A.Say(T.Get("op.not")); } }),
                            new Entry(T.Get("b.remove"), delegate { if (!A.Look || A.Writes) try { File.Delete(f); } catch { } A.Mods.Touch(); read(); }) };
                    }));
                }
                s.Settle();
            };
            var top = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 0, 12, 14) };
            top.Children.Add(new Btn(T.Get("b.new"), Look2.Plain, delegate
            {
                string dump = Path.Combine(A.P.Gt5, "textures", "dump"), hash; int w, h; bool rect;
                string tex = Files2.One(T.Get("op.texture") + "|*.png;*.dds", Directory.Exists(dump) ? dump : A.P.Gt5); if (tex == null) return;
                if (!TexturePicture.Parse(Path.GetFileName(tex), out hash, out w, out h, out rect)) { A.Say(T.Get("op.notsaved")); return; }
                string pic = Files2.One(T.Get("op.picture") + "|*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff"); if (pic == null) return;
                string err; if (TexturePicture.Make(tex, pic, Dir(A), out err) == null) { ProblemReport.Log(A.P, "own picture: " + err); A.Say(T.Get("op.not")); return; }
                A.Mods.Touch(); read();
            }));
            read();
            var d = new DockPanel(); DockPanel.SetDock(top, Dock.Top); d.Children.Add(top); d.Children.Add(new Scroll(p));
            s.Sheet2(T.Get("mk.pictures"), d, 760, 500, null);
        }
    }

    // Liveries: a new one is made in the editor (LiveryEditor.cs), or takes the textures of the cars seen in the last quarter of an hour as
    // pictures any paint program changes; then it is made.
    static class Liveries
    {
        public static void Open(Shell s)
        {
            var A = s.A; var p = new RowList();
            foreach (string x in A.Mods.Liveries())
            {
                string name = x, dir = Path.Combine(A.P.Gt5, "liveries", x);
                p.Add(name, null, new WithMenu(new Buttons(new Btn(T.Get("b.edit"), Look2.Plain, delegate { s.CloseAll(); new LiverySheets(s, dir).Open(); }), new Btn(T.Get("b.use"), Look2.Plain, delegate { s.CloseAll(); A.Mods.TexPack("m.livery", null, "livery-make"); })), delegate
                {
                    return new[] {
                        new Entry(T.Get("b.folder"), delegate { A.OpenFolder(dir); }),
                        new Entry(T.Get("b.share"), delegate { string z = Files2.Save("Zip|*.zip", name + ".zip"); if (z == null) return; s.CloseAll(); A.Mods.TexPack("m.livery", delegate (bool ok) { if (ok) Files2.Show(z); }, "livery-zip", "--name", name, "--out", z); }),
                        new Entry(T.Get("b.remove"), delegate { s.Ask(string.Format(T.Get("sure.remove"), name), null, T.Get("b.remove"), T.Get("b.cancel"), delegate { if (!A.Look) try { Directory.Delete(dir, true); } catch (Exception e) { A.Say(e.Message); return; } s.CloseAll(); Open(s); }, null); }) };
                }));
            }
            var top = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 0, 12, 14) };
            top.Children.Add(new Btn(T.Get("le.program"), Look2.Text, delegate
            {
                string name = "Livery " + DateTime.Now.ToString("yyyy-MM-dd HHmm", CultureInfo.InvariantCulture); s.CloseAll();
                A.Mods.TexPack("m.livery", delegate (bool ok) { if (ok) A.OpenFolder(Path.Combine(A.P.Gt5, "liveries", name)); }, "livery-new", "--name", name, "--minutes", "15");
            }) { Margin = new Thickness(0, 0, 8, 0) });
            top.Children.Add(new Btn(T.Get("b.new"), Look2.Plain, delegate { s.CloseAll(); new LiverySheets(s, null).Open(); }));
            var d = new DockPanel(); DockPanel.SetDock(top, Dock.Top); d.Children.Add(top); d.Children.Add(new Scroll(p));
            s.Sheet2(T.Get("mk.liveries"), d, 760, 500, null);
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
                p.Children.Clear();
                foreach (var x in ModTools.Rows(r, "profiles"))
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
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_SETS_FILE"); if (!string.IsNullOrEmpty(test)) show(ModTools.Json(File.ReadAllText(test)));
            s.Sheet2(T.Get("mk.sets"), d, 760, 500, delegate { open = false; });
            read();
        }
    }
}
