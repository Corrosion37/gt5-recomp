// Edit save > Laps (one of them to the time trial on Discord), Ghosts (as a code or a file) and Pictures (the game's profile pictures).
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    // The laps the game writes to GT5\laps\laps.txt (GT5_LAP_POST=1): "<UTC time>\t<ms>\tcourse=<code>\tcars=<n>...". A changed car or tyre grip
    // (changed=1) and the autopilot (ai=1) are marked there.
    class Lap
    {
        public DateTime When; public int Ms, Cars; public bool Changed, Ai; public string Course = "", Line = "";
        public static string FileOf(Paths p) { return Path.Combine(p.Gt5, "laps", "laps.txt"); }
        // The newest first. A time that is there already is left out: a replay writes the lap again, without its marks.
        public static List<Lap> Read(string file, int max)
        {
            var o = new List<Lap>(); var seen = new HashSet<int>(); HashSet<string> changed = new HashSet<string>(), ai = new HashSet<string>();
            string[] lines;
            try { if (!File.Exists(file)) return o; lines = File.ReadAllLines(file, Encoding.UTF8); } catch { return o; }
            foreach (string s in lines) { string[] c = s.Trim().Split('\t'); if (c.Length < 3) continue; if (Array.IndexOf(c, "changed=1") >= 2) changed.Add(c[1]); if (Array.IndexOf(c, "ai=1") >= 2) ai.Add(c[1]); }
            for (int i = lines.Length - 1; i >= 0 && o.Count < max; i--)
            {
                string[] c = lines[i].Trim().Split('\t'); DateTime when; int ms;
                if (c.Length < 2 || !DateTime.TryParse(c[0], CultureInfo.InvariantCulture, DateTimeStyles.AdjustToUniversal | DateTimeStyles.AssumeUniversal, out when) ||
                    !int.TryParse(c[1], NumberStyles.None, CultureInfo.InvariantCulture, out ms) || ms < 5000 || ms > 30 * 60000 || !seen.Add(ms)) continue;
                var l = new Lap { When = when, Ms = ms, Line = lines[i].Trim(), Changed = changed.Contains(c[1]), Ai = ai.Contains(c[1]) };
                for (int k = 2; k < c.Length; k++)
                    if (c[k].StartsWith("course=", StringComparison.Ordinal)) l.Course = c[k].Substring(7);
                    else if (c[k].StartsWith("cars=", StringComparison.Ordinal)) int.TryParse(c[k].Substring(5), out l.Cars);
                o.Add(l);
            }
            return o;
        }
    }

    class LapsPart : SavePart
    {
        const string BotDefault = "https://workshop-roles.lack-age-im.workers.dev";
        static string Bot { get { string u = Environment.GetEnvironmentVariable("GT5_LAPS_URL"); return string.IsNullOrEmpty(u) ? BotDefault : u.TrimEnd('/'); } }
        string Dir { get { return Path.Combine(A.P.Root ?? A.P.Gt5, ".gt5", "laps"); } }
        string token = "", linked = ""; readonly HashSet<string> sent = new HashSet<string>();
        List<Lap> laps = new List<Lap>(); Dictionary<string, object> trial, courses = new Dictionary<string, object>(); bool asked;

        protected override void Read()
        {
            if (A.S.Get("GT5_LAP_POST") != "1") { A.S.Set("GT5_LAP_POST", "1"); A.Save(); }
            Link(); laps = Lap.Read(Lap.FileOf(A.P), 60); trial = null; asked = false; Show();
            if (laps.Exists(delegate (Lap l) { return l.Course != ""; })) A.Saves.Ask("ghosts.py", new[] { "courses" }, delegate (Answer a) { if (!a.Ok || !Here) return; courses = a.R; Show(); });
            if (A.Look) A.Saves.Ask("laps", new[] { "challenge" }, delegate (Answer a) { if (Here) Trial(a.Ok ? a.R : null); });
            else Net.Call(A, "GET", Bot + "/api/challenge", null, "", delegate (int status, Dictionary<string, object> d) { if (Here) Trial(status == 200 && Text(d, "track") != "" ? d : null); });
        }
        void Trial(Dictionary<string, object> d) { asked = true; trial = d; Show(); }

        void Show()
        {
            var p = new RowList { Margin = new Thickness(12, 0, 12, 12) }; Value v; bool on = token != "";
            if (!on) v = new Buttons(new Btn(T.Get("sv.a.link"), Look2.Plain, AskLink));
            else v = new WithMenu(new Word(linked), delegate { return new[] { new Entry(T.Get("sv.a.unlink"), Unlink) }; });
            int best = Js.Int(trial, "best_ms", 0);
            p.Add(T.Get("sv.a.trial"), trial == null ? (asked ? T.Get("sv.a.notrial") : "...") : PageMods.Under(Text(trial, "track"), Text(trial, "car"), best > 0 ? Js.Lap(best) : ""), v);
            var list = new BigList(); var l = new List<Line>();
            foreach (var x in laps) l.Add(new Line { Id = x.Line, Name = Js.Lap(x.Ms), More = PageMods.Under(Track(x), x.When.ToLocalTime().ToString("g", CultureInfo.CurrentCulture)), Right = sent.Contains(x.Line) ? T.Get("sv.a.sent") : x.Ai ? T.Get("sv.a.ai") : x.Changed ? T.Get("sv.a.changed") : "", Tag = x });
            list.Set(l); list.Pick += delegate (Line x) { Send((Lap)x.Tag); };
            var d = new DockPanel(); DockPanel.SetDock(p, Dock.Top); d.Children.Add(p); d.Children.Add(l.Count == 0 ? (FrameworkElement)new Nothing(T.Get("sv.a.none"), null, "empty") : list);
            Put(d);
        }
        Dictionary<string, object> Course(Lap l) { return l.Course == "" ? null : Js.Sub(courses, l.Course); }
        string Track(Lap l) { return Text(Course(l), "name"); }
        // The game named the lap's track, and it isn't the trial's.
        bool Elsewhere(Lap l)
        {
            var c = Course(l); string want = Text(trial, "course");
            return c != null && want != "" && (Text(c, "label") != want || ModTools.True(c, "reverse") != ModTools.True(trial, "reverse"));
        }
        void Send(Lap l)
        {
            if (sent.Contains(l.Line)) return;
            if (trial == null) { S.Say(T.Get("sv.a.notrial")); return; }
            if (l.Ai || l.Changed || Elsewhere(l)) { S.Say(T.Get(l.Ai ? "sv.a.f.ai" : l.Changed ? "sv.a.f.changed" : "sv.a.f.other")); return; }
            if (token == "") { AskLink(); return; }
            string[] input = { "pad", "wheel", "keyboard" }, assists = { "off", "on" }; Layer sheet = null;
            var how = new Segments(new[] { T.Get("sv.a.pad"), T.Get("sv.a.wheel"), T.Get("sv.a.keys") }, -1); var help = new Segments(new[] { T.Get("off"), T.Get("on") }, -1);
            var t = Ui.Label(string.Format(T.Get("sv.a.sure"), Text(trial, "track"), Text(trial, "car")), 14.5, Ui.Dim); t.TextWrapping = TextWrapping.Wrap; t.TextTrimming = TextTrimming.None; t.Margin = new Thickness(12, 0, 12, 12);
            var p = new RowList(); p.Add(T.Get("sv.a.with"), null, how); p.Add(T.Get("sv.a.assists"), null, help);
            var go = new Btn(T.Get("sv.a.send"), Look2.Main, delegate
            {
                S.Close(sheet);
                var body = new Dictionary<string, object> { { "ms", l.Ms }, { "track", Text(trial, "track") }, { "car", Text(trial, "car") } };
                string label = Text(Course(l), "label"); if (label != "") body["course"] = label;
                if (how.Chosen >= 0) body["input"] = input[how.Chosen]; if (help.Chosen >= 0) body["assists"] = assists[help.Chosen];
                Net.Call(A, "POST", Bot + "/api/lap", body, token, delegate (int status, Dictionary<string, object> d)
                {
                    if (status == 401) { token = linked = ""; Keep(); }
                    bool ok = status == 200 && ModTools.True(d, "posted"); S.Say(ok ? T.Get("sv.a.sent") : Said(status, d));
                    if (ok) { sent.Add(l.Line); try { Directory.CreateDirectory(Dir); File.AppendAllText(Path.Combine(Dir, "posted.txt"), l.Line + "\r\n", new UTF8Encoding(false)); } catch { } }
                    if (Here) Show();
                });
            }) { HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 22, 10, 0) };
            var all = new StackPanel(); all.Children.Add(t); all.Children.Add(p); all.Children.Add(go);
            sheet = S.Sheet2(Js.Lap(l.Ms), all, 700, -460, null);
        }
        static string Said(int status, Dictionary<string, object> d) { string e = Text(d, "error"); if (e == "") e = Text(d, "message"); return status != 0 && e != "" ? e : T.Get("sv.f.server"); }

        // -- the link to the player's name on Discord: a code from there, once --
        void AskLink()
        {
            Sheets.Type(S, T.Get("sv.a.link"), "", T.Get("sv.a.linkcode"), 12, T.Get("sv.a.link"), delegate (string s)
            {
                string code = Regex.Replace(s, "[^A-Za-z0-9]", "").ToUpperInvariant(); if (code.Length != 8) { S.Say(T.Get("sv.f.code")); return false; }
                Net.Call(A, "POST", Bot + "/api/link", new Dictionary<string, object> { { "code", code } }, "", delegate (int status, Dictionary<string, object> d)
                {
                    if (status != 200 || Text(d, "token") == "") { S.Say(Said(status, d)); return; }
                    token = Text(d, "token"); linked = Text(d, "name"); Keep(); if (Here) Show();
                });
                return true;
            });
        }
        void Unlink() { string old = token; token = linked = ""; Keep(); Show(); Net.Call(A, "POST", Bot + "/api/unlink", null, old, delegate { }); }
        void Link()
        {
            token = linked = ""; sent.Clear();
            if (A.Look) return;
            try
            {
                string f = Path.Combine(Dir, "link.txt"), g = Path.Combine(Dir, "posted.txt");
                if (File.Exists(f)) { string[] l = File.ReadAllLines(f, Encoding.UTF8); if (l.Length > 0) token = l[0].Trim(); if (l.Length > 1) linked = l[1].Trim(); }
                if (File.Exists(g)) foreach (string s in File.ReadAllLines(g, Encoding.UTF8)) sent.Add(s.Trim());
            }
            catch { }
        }
        void Keep()
        {
            try { Directory.CreateDirectory(Dir); string f = Path.Combine(Dir, "link.txt"); if (token == "") File.Delete(f); else File.WriteAllLines(f, new[] { token, linked }, new UTF8Encoding(false)); } catch { }
        }
    }

    // One-lap replays of Time Trial: shared as a code of six letters or as a file.
    class GhostsPart : SavePart
    {
        const string File1 = "GT5 ghost (*.gt5ghost)|*.gt5ghost";
        protected override void Read() { Ask("ghosts.py", new[] { "list" }, delegate (Answer a) { Show(a.R); }); }
        void Show(Dictionary<string, object> r)
        {
            var p = new RowList { Margin = new Thickness(12, 0, 12, 0) };
            foreach (var g in ModTools.Rows(r, "ghosts"))
            {
                string slot = Text(g, "slot"), track = Text(g, "course") == "" ? "?" : Text(g, "course"), time = Text(g, "time"); if (slot == "") continue; bool there = ModTools.True(g, "file_exists");
                var x = new Line { Id = slot, Name = track, Right = time };
                var row = new TimeRow(time, track, PageMods.Under(Text(g, "car"), Day(Text(g, "date"))), !there ? (Value)new WithMenu(null, delegate { return new[] { Remove(x) }; }) : new WithMenu(new Buttons(new Btn(T.Get("b.share"), Look2.Plain, delegate { Share(x); })), delegate
                {
                    return new[]
                    {
                        new Entry(T.Get("rm.save"), delegate { string f = Files2.Save(File1, "GT5 ghost " + Regex.Replace(x.Name + " " + x.Right, "[\\\\/:*?\"<>|]", "").Trim() + ".gt5ghost"); if (f != null) A.Saves.Ask("ghosts.py", new[] { "export", x.Id, f }, delegate (Answer a) { S.Say(a.Ok ? T.Get("sv.saved") : SaveWork.Line(a)); }); }),
                        Remove(x),
                    };
                }));
                if (!there) row.Opacity = 0.5; p.Children.Add(row); p.Children.Add(new Border { Height = 1, Background = Ui.Line });
            }
            if (p.Children.Count == 0) { Put(new Nothing(T.Get("sv.h.none"), Add(), "empty")); return; }
            var top = new DockPanel { Margin = new Thickness(0, 4, 12, 12) }; var b = Add(); b.HorizontalAlignment = HorizontalAlignment.Right; top.Children.Add(b);
            var d = new DockPanel(); DockPanel.SetDock(top, Dock.Top); d.Children.Add(top); d.Children.Add(new Scroll(p)); Put(d);
        }
        static string Day(string s) { DateTime d; return DateTime.TryParse(s, out d) ? d.ToString("d") : s; }
        Entry Remove(Line x) { return new Entry(T.Get("b.remove"), delegate { S.Ask(string.Format(T.Get("sure.remove"), x.Name + ", " + x.Right), null, T.Get("b.remove"), T.Get("b.cancel"), delegate { Change("ghosts.py", new[] { "remove", x.Id }, null); }, null); }); }
        // A lap: its time stands where another row has a picture.
        class TimeRow : Row
        {
            public TimeRow(string time, string name, string under, Value v) : base(name, under == "" ? null : under, v)
            {
                MinHeight = 66; var pic = (Border)((Grid)Child).Children[0]; pic.Visibility = Visibility.Visible; pic.Width = 118; pic.Height = 46; pic.Margin = new Thickness(0, 8, 16, 8); pic.CornerRadius = new CornerRadius(6);
                var t = Ui.Bold(time == "" ? "-:--.---" : time, 17, Ui.Text); t.FontFamily = Ui.Wide; t.HorizontalAlignment = HorizontalAlignment.Center; pic.Child = t;
            }
        }
        Btn Add()
        {
            Btn b = null;
            b = new Btn(T.Get("b.add"), Look2.Plain, delegate
            {
                Rect r = Ui.Where(b, S); Action<Answer> ok = delegate { S.Say(T.Get("sv.h.added")); };
                S.OpenMenu(new Rect(r.Right - 220, r.Top, 220, r.Height), 220, new[] {
                    new Entry(T.Get("sv.code"), delegate { Codes.Ask(S, T.Get("sv.h.add"), delegate (string c) { Change("ghosts.py", new[] { "download", c }, ok); }); }),
                    new Entry(T.Get("rm.load"), delegate { string f = Files2.One(File1); if (f != null) Change("ghosts.py", new[] { "import", f }, ok); }) });
            }) { Margin = new Thickness(12, 0, 0, 0) };
            return b;
        }
        // Not with another tyre grip than the game's: the lap would be no fair one to beat.
        void Share(Line x)
        {
            foreach (string k in new[] { "GT5_GRIP_COMFORT", "GT5_GRIP_SPORTS", "GT5_GRIP_RACING" }) { string v = A.S.Get(k).Trim(); if (v != "" && v != "100") { S.Say(T.Get("sv.h.grip")); return; } }
            A.Saves.Ask("ghosts.py", new[] { "upload", x.Id }, delegate (Answer a)
            {
                if (!a.Ok) { if (a.Why != "look") S.Say(SaveWork.Line(a)); return; }
                string code = Text(a.R, "code"); Sheets.Code(S, x.Name, code, string.Format(T.Get("sv.h.line"), PageMods.Under(x.Name, Text(a.R, "car"), x.Right), code));
            });
        }
    }

    // The pictures a player's profile can have, in USRDIR\photo: photoNNNN.jpg with a small photoNNNN_t.jpg, both square. The game's own are kept in
    // GT5\photo-backup.
    static class ProfilePictures
    {
        public static List<string> Names(string dir)
        {
            var l = new List<string>();
            try
            {
                if (dir != null && Directory.Exists(dir))
                    foreach (string t in Directory.GetFiles(dir, "*_t.jpg"))
                    {
                        string n = Path.GetFileName(t); n = n.Substring(0, n.Length - 6);
                        if (n != "" && File.Exists(Path.Combine(dir, n + ".jpg"))) l.Add(n);
                    }
            }
            catch { }
            l.Sort(StringComparer.OrdinalIgnoreCase);
            return l;
        }
        // Read whole, so its file stays free; null: it isn't one.
        public static Bitmap Read(string file)
        {
            try { using (var ms = new MemoryStream(File.ReadAllBytes(file))) using (var i = System.Drawing.Image.FromStream(ms)) return new Bitmap(i); } catch { return null; }
        }
        // The middle square of it, w x h; see-through is black, as in the game's own.
        public static Bitmap Fit(System.Drawing.Image src, int w, int h)
        {
            int side = Math.Min(src.Width, src.Height); var b = new Bitmap(w, h, System.Drawing.Imaging.PixelFormat.Format24bppRgb);
            using (var g = Graphics.FromImage(b)) using (var ia = new System.Drawing.Imaging.ImageAttributes())
            {
                g.Clear(Color.Black); g.InterpolationMode = InterpolationMode.HighQualityBicubic; g.PixelOffsetMode = PixelOffsetMode.HighQuality; g.CompositingQuality = CompositingQuality.HighQuality;
                ia.SetWrapMode(WrapMode.TileFlipXY);        // no dark rim
                g.DrawImage(src, new Rectangle(0, 0, w, h), (src.Width - side) / 2, (src.Height - side) / 2, side, side, GraphicsUnit.Pixel, ia);
            }
            return b;
        }
        static void Jpeg(Bitmap b, string to, string scratch)
        {
            System.Drawing.Imaging.ImageCodecInfo jpg = null; foreach (var c in System.Drawing.Imaging.ImageCodecInfo.GetImageEncoders()) if (c.MimeType == "image/jpeg") jpg = c;
            string tmp = Path.Combine(scratch, "new_" + Path.GetFileName(to));
            using (var ps = new System.Drawing.Imaging.EncoderParameters(1)) { ps.Param[0] = new System.Drawing.Imaging.EncoderParameter(System.Drawing.Imaging.Encoder.Quality, 95L); b.Save(tmp, jpg, ps); }
            File.Copy(tmp, to, true); File.Delete(tmp);
        }
        // Another picture in the place of one, in the sizes the game's have. False: the file is no picture.
        public static bool Replace(string dir, string keep, string n, string file)
        {
            using (var src = Read(file))
            {
                if (src == null) return false;
                Directory.CreateDirectory(keep);
                foreach (string f in new[] { n + ".jpg", n + "_t.jpg" })
                {
                    string at = Path.Combine(dir, f), kept = Path.Combine(keep, f); var s = new System.Drawing.Size(320, 320);
                    using (var old = Read(at)) if (old != null) s = old.Size;
                    if (!File.Exists(kept)) File.Copy(at, kept);
                    using (var b = Fit(src, s.Width, s.Height)) Jpeg(b, at, keep);
                }
            }
            return true;
        }
        public static void Restore(string dir, string keep, string n)
        {
            foreach (string f in new[] { n + ".jpg", n + "_t.jpg" }) { string kept = Path.Combine(keep, f); if (!File.Exists(kept)) continue; File.Copy(kept, Path.Combine(dir, f), true); File.Delete(kept); }
        }
    }
    class PicturesPart : SavePart
    {
        protected override void Read()
        {
            string id, usr = Tracks.Usr(A, out id), dir = usr == null ? null : Path.Combine(usr, "photo"), keep = Path.Combine(A.P.Gt5, "photo-backup", string.IsNullOrEmpty(id) ? "game" : id);
            var p = new RowList(); int k = 0;
            foreach (string name in ProfilePictures.Names(dir))
            {
                string n = name, file = Path.Combine(dir, n + ".jpg"); BitmapSource pic = Square(file); if (pic == null) continue;
                bool own = File.Exists(Path.Combine(keep, n + ".jpg"));
                var b = new Buttons(new Btn(T.Get("b.replace"), Look2.Plain, delegate
                {
                    string f = Files2.One("*.jpg, *.png, *.bmp, *.gif, *.tif|*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.tif;*.tiff"); if (f == null || !May()) return;
                    Do(delegate { return ProfilePictures.Replace(dir, keep, n, f); });
                }));
                var row = p.Add(string.Format(T.Get("sv.picture"), ++k), null, own ? new WithMenu(b, delegate { return new[] { new Entry(T.Get("original"), delegate { if (May()) Do(delegate { ProfilePictures.Restore(dir, keep, n); return true; }); }) }; }) : (Value)b);
                row.Icon(pic, true);
            }
            Put(k == 0 ? (FrameworkElement)new Nothing(T.Get("sv.nopictures"), null, "empty") : new Scroll(p));
        }
        void Do(Func<bool> what)
        {
            try { if (!what()) S.Say(T.Get("sv.f.file")); } catch (Exception e) { ProblemReport.Log(A.P, "profile picture: " + e.Message); S.Say(T.Get("sv.f.save") + " " + T.Get("up.same")); }
            Read();
        }
        static BitmapSource Square(string file)
        {
            try
            {
                var i = new BitmapImage(); i.BeginInit(); i.CacheOption = BitmapCacheOption.OnLoad; i.StreamSource = new MemoryStream(File.ReadAllBytes(file)); i.EndInit(); i.Freeze();
                return i.PixelWidth == i.PixelHeight && i.PixelWidth <= 1024 ? i : null;
            }
            catch { return null; }
        }
    }
}
