// GT5 Course Maker: the player's tracks in the game's own folders, and the small pictures the game shows
// for them. A saved track is hdd0\game\<title id>\USRDIR\course\courseNNNN.pwy, with PNG pictures of the same
// name in course\L (384 x 216) and course\M (192 x 108).
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Text.RegularExpressions;

namespace Gt5CourseMaker
{
    class GameFolder
    {
        public string TitleId, UsrDir;
        public string CourseDir { get { return Path.Combine(UsrDir, "course"); } }
        public string Label
        {
            get
            {
                string r;
                switch (TitleId)
                {
                    case "BCES00569": r = S.Get("region.eu"); break;
                    case "BCUS98114": r = S.Get("region.us"); break;
                    case "BCAS20108": r = S.Get("region.asia"); break;
                    case "BCJS30001": r = S.Get("region.jp"); break;
                    default: r = S.Get("region.other"); break;
                }
                return r + " (" + TitleId + ")";
            }
        }
    }

    class GameTrack
    {
        public int Slot;
        public string Pwy, ThumbL, ThumbM;
        public DateTime When;
        public long Size;
        public string Name { get { return "course" + Slot.ToString("0000"); } }

        // What the file itself says (read on first use): title, author, length; Problem when it can't be read.
        bool described;
        string title, author, problem;
        double length;
        void Describe()
        {
            if (described) return;
            described = true;
            try
            {
                var p = PwyFormat.Read(Pwy);
                title = p.Title; author = p.Author; length = p.Road != null ? p.Road.Length : 0;
            }
            catch (Exception ex) { problem = ex is NotSupportedException ? S.Get("err.pwykey") : S.Get("err.notpwy"); }
        }
        public string Title { get { Describe(); return string.IsNullOrEmpty(title) ? Name : title; } }
        public string Author { get { Describe(); return author ?? ""; } }
        public double Length { get { Describe(); return length; } }
        public string Problem { get { Describe(); return problem; } }
    }

    static class GameStore
    {
        public static string Gt5Dir;     // the install's GT5 folder (or a folder with hdd0 in it)

        // Where the game is: --game <folder>, else next to this program (the install folder has GT5 in it).
        public static void Find(string given)
        {
            var tries = new List<string>();
            if (!string.IsNullOrEmpty(given)) tries.Add(given);
            string here = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\');
            tries.Add(Path.Combine(here, "GT5")); tries.Add(here);
            string up = Path.GetDirectoryName(here);
            if (up != null) tries.Add(Path.Combine(up, "GT5"));
            foreach (var t in tries)
            {
                try
                {
                    if (Directory.Exists(Path.Combine(t, "hdd0"))) { Gt5Dir = t; return; }
                    if (Directory.Exists(Path.Combine(Path.Combine(t, "GT5"), "hdd0"))) { Gt5Dir = Path.Combine(t, "GT5"); return; }
                }
                catch { }
            }
            Gt5Dir = null;
        }

        static readonly Regex TitleRx = new Regex("^[A-Z]{4}[0-9]{5}$");
        public static List<GameFolder> Folders()
        {
            var l = new List<GameFolder>();
            if (Gt5Dir == null) return l;
            string games = Path.Combine(Path.Combine(Gt5Dir, "hdd0"), "game");
            if (!Directory.Exists(games)) return l;
            foreach (var d in Directory.GetDirectories(games))
            {
                string id = Path.GetFileName(d);
                if (!TitleRx.IsMatch(id)) continue;
                string usr = Path.Combine(d, "USRDIR");
                if (!Directory.Exists(usr)) continue;
                // Only the game's own folder (it has its data or a course folder), not an update's alone.
                if (!Directory.Exists(Path.Combine(usr, "course")) && !File.Exists(Path.Combine(d, "PARAM.SFO"))) continue;
                l.Add(new GameFolder { TitleId = id, UsrDir = usr });
            }
            // The folder with tracks first, then the most recently used.
            l.Sort(delegate(GameFolder a, GameFolder b)
            {
                bool ta = Directory.Exists(a.CourseDir), tb = Directory.Exists(b.CourseDir);
                if (ta != tb) return ta ? -1 : 1;
                return Directory.GetLastWriteTimeUtc(b.UsrDir).CompareTo(Directory.GetLastWriteTimeUtc(a.UsrDir));
            });
            return l;
        }

        static readonly Regex CourseRx = new Regex("^course([0-9]{4})\\.pwy$", RegexOptions.IgnoreCase);
        public static List<GameTrack> Tracks(GameFolder f)
        {
            var l = new List<GameTrack>();
            if (f == null || !Directory.Exists(f.CourseDir)) return l;
            foreach (var fi in new DirectoryInfo(f.CourseDir).GetFiles("course*.pwy"))
            {
                var m = CourseRx.Match(fi.Name);
                if (!m.Success) continue;
                int slot = int.Parse(m.Groups[1].Value);
                var t = new GameTrack { Slot = slot, Pwy = fi.FullName, When = fi.LastWriteTime, Size = fi.Length };
                string png = Path.ChangeExtension(fi.Name, ".png");
                string L = Path.Combine(Path.Combine(f.CourseDir, "L"), png), M = Path.Combine(Path.Combine(f.CourseDir, "M"), png);
                if (File.Exists(L)) t.ThumbL = L;
                if (File.Exists(M)) t.ThumbM = M;
                l.Add(t);
            }
            l.Sort(delegate(GameTrack a, GameTrack b) { return a.Slot.CompareTo(b.Slot); });
            return l;
        }

        // The first number with no track: course0001, course0002, ...
        public static int FreeSlot(GameFolder f)
        {
            var used = new HashSet<int>();
            foreach (var t in Tracks(f)) used.Add(t.Slot);
            for (int i = 1; i <= 9999; i++) if (!used.Contains(i)) return i;
            return -1;
        }

        public static string PwyPath(GameFolder f, int slot) { return Path.Combine(f.CourseDir, "course" + slot.ToString("0000") + ".pwy"); }

        // A picture file read without keeping it locked.
        public static Image LoadImage(string path)
        {
            if (path == null) return null;
            try { using (var ms = new MemoryStream(File.ReadAllBytes(path))) using (var im = Image.FromStream(ms)) return new Bitmap(im); }
            catch { return null; }
        }

        public static string ThumbPath(GameFolder f, int slot, string size)
        {
            return Path.Combine(Path.Combine(f.CourseDir, size), "course" + slot.ToString("0000") + ".png");
        }

        // A copy of a track and its pictures before they are replaced: <GT5 folder>\coursemaker_backups\<title id>.
        public static string Backup(GameFolder f, int slot)
        {
            string pwy = PwyPath(f, slot);
            if (!File.Exists(pwy)) return null;
            string dir = Path.Combine(Path.Combine(Gt5Dir ?? f.UsrDir, "coursemaker_backups"), f.TitleId);
            Directory.CreateDirectory(dir);
            string stem = Path.Combine(dir, "course" + slot.ToString("0000") + "-" + DateTime.Now.ToString("yyyyMMdd-HHmmss"));
            File.Copy(pwy, stem + ".pwy", true);
            foreach (var size in new[] { "L", "M" })
            {
                string png = ThumbPath(f, slot, size);
                if (File.Exists(png)) File.Copy(png, stem + "-" + size + ".png", true);
            }
            return dir;
        }

        // The game keeps its track list in memory and writes it back, so the save is changed only while it is closed.
        public static bool GameRunning()
        {
            try { foreach (var p in System.Diagnostics.Process.GetProcessesByName("gt5")) if (p.Id != LandPass.Id) return true; return false; }      // (that one only reads the disc)
            catch { return false; }
        }

        // The decrypted EBOOT.elf the install keeps (its save key, for regions without a built-in one).
        public static string Eboot()
        {
            if (Gt5Dir == null) return null;
            foreach (var p in new[] { Path.Combine(Path.Combine(Gt5Dir, "input"), "EBOOT.elf"),
                                      Path.Combine(Path.Combine(Path.GetDirectoryName(Gt5Dir) ?? "", "input"), "EBOOT.elf") })
                if (File.Exists(p)) return p;
            return null;
        }
    }

    // Writing a track into the game's save.
    static class GameSave
    {
        // The track as it goes to the game: the section boundaries match the sections, the parts nobody knows come from a
        // track the game made (when there is one).
        public static TrackProject ForGame(TrackProject project, GameFolder f)
        {
            var p = project.Clone(); var road = p.Road;
            if (road.Edited && f != null)
                foreach (var t in GameStore.Tracks(f)) { try { road = RoadEdit.Adopt(road, PwyFormat.Read(t.Pwy).Road); break; } catch { } }
            p.Road = RoadEdit.ForSave(road, p); return p;
        }

        // Over an existing place: a copy of what is there first, then the track and its two pictures, then its entry
        // in the game's track list brought up to date (by the install's helper, when there is one).
        // listed: 1 its list entry was brought up to date, 0 it has none, -1 it couldn't be (no helper, or it failed).
        public static void Replace(TrackProject p, GameFolder f, int slot, out int listed, out string backups)
        {
            string pwy = GameStore.PwyPath(f, slot);
            var key = PwyFormat.KeyFor(f, pwy);
            if (key == null) throw new NotSupportedException(S.Get("err.pwykey"));
            RoadEdit.Require(p.Road);                                  // the game's rules, before anything is touched
            byte[] check = PwyFormat.BuildPlain(p);
            PwyFormat.Parse(check);                                   // it must read back before anything is replaced
            using (SaveLock.Take(f.UsrDir))                           // not while the launcher's helpers change the save
            {
                backups = GameStore.Backup(f, slot);
                Directory.CreateDirectory(f.CourseDir);
                PwyFormat.Write(pwy, p, key);
                Thumbs.Save(p.Road, f.CourseDir, "course" + slot.ToString("0000"));
                listed = RefreshListEntry(f, slot);
            }
        }

        // Into the next free place, through the helper, which adds the track-list entry. The place, or -1.
        public static int AddNew(TrackProject p, GameFolder f, out string said)
        {
            said = "";
            if (!CourseHelper.Available) { said = S.Get("sg.nohelper"); return -1; }
            RoadEdit.Require(p.Road);
            string zip = Path.Combine(Path.GetTempPath(), "gt5coursemaker-" + Guid.NewGuid().ToString("N") + ".zip");
            try
            {
                TrackZip.Write(zip, p);
                int code = CourseHelper.Run(f, out said, "import", zip); if (code != 0) { if (code > 0) said = CourseHelper.Words(said); return -1; }
                var m = Regex.Match(said, "course([0-9]{4})\\.pwy");
                return m.Success ? int.Parse(m.Groups[1].Value) : GameStore.FreeSlot(f) - 1;
            }
            finally { try { File.Delete(zip); } catch { } }
        }

        // The game's track list keeps each track's title, length and numbers: brought up to date from the file just
        // written (the helper reads the track and writes it back, which updates its list entry).
        public static int RefreshListEntry(GameFolder f, int slot)
        {
            if (!CourseHelper.Available) return -1;
            string json = Path.Combine(Path.GetTempPath(), "gt5coursemaker-" + Guid.NewGuid().ToString("N") + ".json");
            string pwy = GameStore.PwyPath(f, slot);
            var before = new HashSet<string>(Directory.GetFiles(f.CourseDir, Path.GetFileName(pwy) + ".backup-*"));
            try
            {
                string said;
                if (CourseHelper.Run(f, out said, "read", slot.ToString(), json) != 0) return -1;
                if (CourseHelper.Run(f, out said, "write", slot.ToString(), json) != 0) return -1;
                return said.Contains("not in the game's list") ? 0 : 1;
            }
            catch { return -1; }
            finally
            {
                try { File.Delete(json); } catch { }
                // The helper keeps a copy of the file it rewrites: that is the file just written (the track that was
                // there before is in coursemaker_backups).
                try { foreach (var b in Directory.GetFiles(f.CourseDir, Path.GetFileName(pwy) + ".backup-*")) if (!before.Contains(b)) File.Delete(b); } catch { }
            }
        }
    }

    // A track to share: the zip the install's track helper makes with "export" and takes with "import" (course.pwy
    // unencrypted, the two pictures, and a short course.json).
    static class TrackZip
    {
        public static void Write(string path, TrackProject p)
        {
            RoadEdit.Require(p.Road);
            byte[] plain = PwyFormat.BuildPlain(p);
            var w = new JsonWriter();
            w.Begin();
            w.Str("format", "gt5-course-track"); w.Num("version", 1); w.Str("pwy", "plain");
            w.Str("title", p.Title); w.Str("author", p.Author);
            w.Str("template_course_code", "0x" + p.Road.TemplateCode.ToString("x16"));
            w.Str("comment", p.Road != null && p.Road.Circuit != null ? "Map data (c) OpenStreetMap contributors, ODbL" : "");
            w.End();
            string tmp = path + ".writing";
            using (var fs = new FileStream(tmp, FileMode.Create, FileAccess.Write))
            using (var z = new System.IO.Compression.ZipArchive(fs, System.IO.Compression.ZipArchiveMode.Create))
            {
                Put(z, "course.json", new System.Text.UTF8Encoding(false).GetBytes(w.ToString()));
                Put(z, "course.pwy", plain);
                foreach (var s in new[] { new object[] { "thumb_M.png", Thumbs.MW, Thumbs.MH }, new object[] { "thumb_L.png", Thumbs.LW, Thumbs.LH } })
                    using (var b = Thumbs.Render(p.Road, (int)s[1], (int)s[2]))
                    using (var ms = new MemoryStream())
                    {
                        b.Save(ms, ImageFormat.Png);
                        Put(z, (string)s[0], ms.ToArray());
                    }
            }
            if (File.Exists(path)) File.Delete(path);
            File.Move(tmp, path);
        }

        static void Put(System.IO.Compression.ZipArchive z, string name, byte[] data)
        {
            var e = z.CreateEntry(name, System.IO.Compression.CompressionLevel.Optimal);
            using (var s = e.Open()) s.Write(data, 0, data.Length);
        }

        // The track in a shared zip (the course.pwy in it, plain or still encrypted).
        public static TrackProject Read(string path)
        {
            using (var fs = File.OpenRead(path))
            using (var z = new System.IO.Compression.ZipArchive(fs, System.IO.Compression.ZipArchiveMode.Read))
            {
                var e = z.GetEntry("course.pwy");
                if (e == null || e.Length > (16 << 20)) throw new InvalidDataException(S.Get("err.notzip"));
                byte[] raw;
                using (var s = e.Open()) using (var ms = new MemoryStream()) { s.CopyTo(ms); raw = ms.ToArray(); }
                if (raw.Length > 0 && raw[0] == 0x0E) return PwyFormat.Parse(raw);
                PwyKey k;
                return PwyFormat.Parse(PwyFormat.Decrypt(raw, out k));
            }
        }
    }

    // The install's track helper (GT5\scripts\course_tracks.py, run with the install's own Python). It adds a track
    // to the game's track list (hdd0\game\<id>\USRDIR\db\system.db, an SQLite file) when a new place is used, and
    // brings a replaced track's list entry up to date.
    static class CourseHelper
    {
        static bool looked;
        static string script, python;

        static void Look()
        {
            if (looked) return;
            looked = true;
            var roots = new List<string>();
            string here = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\');
            for (string d = here; d != null && roots.Count < 4; d = Path.GetDirectoryName(d)) roots.Add(d);
            if (GameStore.Gt5Dir != null) { roots.Add(GameStore.Gt5Dir); string up = Path.GetDirectoryName(GameStore.Gt5Dir); if (up != null) roots.Add(up); }
            foreach (var r in roots)
            {
                try
                {
                    string s1 = Path.Combine(Path.Combine(Path.Combine(r, "GT5"), "scripts"), "course_tracks.py");
                    string s2 = Path.Combine(Path.Combine(r, "scripts"), "course_tracks.py");
                    string s = File.Exists(s1) ? s1 : File.Exists(s2) ? s2 : null;
                    if (s == null) continue;
                    // The install's Python: <install>\venv, next to the GT5 folder.
                    string gt5 = Path.GetDirectoryName(Path.GetDirectoryName(s));
                    foreach (var v in new[] { Path.GetDirectoryName(gt5), gt5 })
                    {
                        if (v == null) continue;
                        string py = Path.Combine(Path.Combine(Path.Combine(v, "venv"), "Scripts"), "python.exe");
                        if (File.Exists(py)) { script = s; python = py; return; }
                    }
                }
                catch { }
            }
        }

        public static bool Available { get { Look(); return script != null; } }

        static string Quote(string a)
        {
            if (a.Length > 0 && a.IndexOfAny(new[] { ' ', '\t', '"' }) < 0) return a;
            var sb = new System.Text.StringBuilder("\"");
            int slashes = 0;
            foreach (char c in a)
            {
                if (c == '\\') { slashes++; continue; }
                if (c == '"') { sb.Append('\\', slashes * 2 + 1); sb.Append('"'); slashes = 0; continue; }
                sb.Append('\\', slashes); slashes = 0; sb.Append(c);
            }
            sb.Append('\\', slashes * 2).Append('"');
            return sb.ToString();
        }

        // Runs the helper for one game folder; the answer is what it printed (its own plain sentences).
        // What the helper's no means, in the player's language (course_tracks.py says it in English).
        public static string Words(string said)
        {
            return S.Get(said.Contains("no free track slot") ? "sg.full" : said.Contains("GT5 is running") ? "sg.running" : said.Contains("changing this save") ? "err.savebusy" : said.Contains("Start the game once") ? "sg.first" : said.Contains("half changed") ? "sg.half" : "sg.failed");
        }

        public static int Run(GameFolder f, out string said, params string[] args)
        {
            Look();
            said = "";
            if (script == null) return -1;
            var all = new List<string> { "-I", script, "--save", f.UsrDir };
            if (f.TitleId != "BCES00569" && f.TitleId != "BCAS20108" && GameStore.Eboot() != null) { all.Add("--eboot"); all.Add(GameStore.Eboot()); }
            if (SelfTest.WriteToo && f.UsrDir.IndexOf("gt5coursemaker-writetest-", StringComparison.Ordinal) > 0) all.Add("--force");   // on its copy only: a game that runs meanwhile has another save
            all.AddRange(args);
            var parts = new List<string>();
            foreach (var a in all) parts.Add(Quote(a));
            var psi = new System.Diagnostics.ProcessStartInfo(python, string.Join(" ", parts.ToArray()))
            {
                UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true,
                StandardOutputEncoding = System.Text.Encoding.UTF8, StandardErrorEncoding = System.Text.Encoding.UTF8,
                WorkingDirectory = Path.GetDirectoryName(script)
            };
            psi.EnvironmentVariables["PYTHONIOENCODING"] = "utf-8";
            string lockHeld = SaveLock.HeldPath(f.UsrDir);            // our own lock: the helper goes ahead under it
            if (lockHeld != null) psi.EnvironmentVariables["GT5_SAVE_LOCK_HELD"] = lockHeld;
            using (var p = System.Diagnostics.Process.Start(psi))
            {
                var err = p.StandardError.ReadToEndAsync();
                var ot = p.StandardOutput.ReadToEndAsync();
                if (!p.WaitForExit(120000)) { try { p.Kill(); } catch { } said = S.Get("err.helperslow"); return -2; }
                string o = ot.Result, e = err.Result;
                said = (o + "\n" + e).Trim();
                if (said.StartsWith("course_tracks: ")) said = said.Substring(15);
                return p.ExitCode;
            }
        }
    }

    // The track's small pictures, drawn as the game's own Course Maker draws them when it saves (the game never
    // redraws them from the track file: Arcade > My Tracks shows course\L, the list icon is course\M). Measured on
    // a picture the game made: the centre line (point 2 of each row) seen from above, x to the right and z down,
    // centred on its bounding box, scaled so the box's half diagonal is 0.86 of half the picture's height.
    //   L (384 x 216): a black band at alpha 153, about 12 px wide, with a 2 px yellow line (255, 220, 36) at alpha 178.
    //   M (192 x 108): an opaque yellow line (230, 216, 36) about 3 px wide in a soft black edge (alpha up to 175).
    // Each pixel mixes the two layers by its distance from the line, as the game's pictures do: where the yellow
    // lies on the band it takes the band's place rather than darkening over it.
    static class Thumbs
    {
        public const int LW = 384, LH = 216, MW = 192, MH = 108;
        const double Fill = 0.86;

        static double Clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

        public static Bitmap Render(StoredRoad g, int w, int h)
        {
            var bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb);
            var px = new int[w * h];                                   // all clear to start with
            if (g != null && g.Rows != null && g.N >= 2)
            {
                bool small = h <= (MH + LH) / 2;                       // the M look up to halfway to the L size
                double k = h / (double)(small ? MH : LH);              // line widths follow the picture size
                double x0 = double.MaxValue, x1 = double.MinValue, y0 = double.MaxValue, y1 = double.MinValue;
                for (int i = 0; i < g.N; i++)
                {
                    x0 = Math.Min(x0, g.Rows[i][6]); x1 = Math.Max(x1, g.Rows[i][6]);
                    y0 = Math.Min(y0, -g.Rows[i][8]); y1 = Math.Max(y1, -g.Rows[i][8]);
                }
                double half = 0.5 * Math.Sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
                double s = Fill * (h / 2.0) / Math.Max(1, half);
                double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
                // The line in pixels (y down = z; the map's Y is -z), points closer than a third of a pixel dropped.
                var lx = new List<double>(); var ly = new List<double>();
                for (int i = 0; i < g.N; i++)
                {
                    double qx = (g.Rows[i][6] - cx) * s + w / 2.0, qy = (g.Rows[i][8] + cy) * s + h / 2.0;
                    int m = lx.Count;
                    if (m > 0 && i < g.N - 1 && Math.Abs(qx - lx[m - 1]) + Math.Abs(qy - ly[m - 1]) < 0.33) continue;
                    lx.Add(qx); ly.Add(qy);
                }
                if (g.Closed && lx.Count > 2 && (lx[0] != lx[lx.Count - 1] || ly[0] != ly[lx.Count - 1])) { lx.Add(lx[0]); ly.Add(ly[0]); }
                // Distance from each pixel's centre to the nearest piece of the line, near the line only.
                double reach = (small ? 4.0 : 6.2) * k + 1;
                var dist = new float[w * h];
                for (int i = 0; i < dist.Length; i++) dist[i] = float.MaxValue;
                for (int j = 0; j + 1 < lx.Count; j++)
                {
                    double ax = lx[j], ay = ly[j], bx = lx[j + 1], by = ly[j + 1];
                    double vx = bx - ax, vy = by - ay, vv = vx * vx + vy * vy;
                    int xa = Math.Max(0, (int)Math.Floor(Math.Min(ax, bx) - reach)), xb = Math.Min(w - 1, (int)Math.Ceiling(Math.Max(ax, bx) + reach));
                    int ya = Math.Max(0, (int)Math.Floor(Math.Min(ay, by) - reach)), yb = Math.Min(h - 1, (int)Math.Ceiling(Math.Max(ay, by) + reach));
                    for (int y = ya; y <= yb; y++)
                        for (int x = xa; x <= xb; x++)
                        {
                            double ux = x + 0.5 - ax, uy = y + 0.5 - ay;
                            double t = vv > 1e-12 ? Math.Max(0, Math.Min(1, (ux * vx + uy * vy) / vv)) : 0;
                            double dx = ux - t * vx, dy = uy - t * vy;
                            float d = (float)Math.Sqrt(dx * dx + dy * dy);
                            if (d < dist[y * w + x]) dist[y * w + x] = d;
                        }
                }
                for (int i = 0; i < px.Length; i++)
                {
                    double d = dist[i];
                    if (d >= reach) continue;
                    double edge, line; int yr, yg, yb, ya;
                    if (small) { edge = 175 * Clamp01((4.0 * k - d) / (1.6 * k)); line = Clamp01(2.1 * k - d); yr = 230; yg = 216; yb = 36; ya = 255; }
                    else { edge = 153 * Clamp01(6.2 * k - d); line = Clamp01(1.5 * k - d); yr = 255; yg = 220; yb = 36; ya = 178; }
                    int a = (int)Math.Round(edge * (1 - line) + ya * line);
                    if (a <= 0) continue;
                    int r = (int)Math.Round(yr * line), gg = (int)Math.Round(yg * line), b = (int)Math.Round(yb * line);
                    px[i] = (a << 24) | (r << 16) | (gg << 8) | b;
                }
            }
            var data = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
            try
            {
                for (int y = 0; y < h; y++)
                    System.Runtime.InteropServices.Marshal.Copy(px, y * w, new IntPtr(data.Scan0.ToInt64() + (long)y * data.Stride), w);
            }
            finally { bmp.UnlockBits(data); }
            return bmp;
        }

        // Both pictures, as courseNNNN.png in course\L and course\M.
        public static void Save(StoredRoad g, string courseDir, string baseName)
        {
            foreach (var size in new[] { new[] { LW, LH }, new[] { MW, MH } })
            {
                string dir = Path.Combine(courseDir, size[0] == LW ? "L" : "M");
                Directory.CreateDirectory(dir);
                using (var b = Render(g, size[0], size[1])) b.Save(Path.Combine(dir, baseName + ".png"), ImageFormat.Png);
            }
        }
    }
}
