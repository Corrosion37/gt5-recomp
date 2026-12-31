// GT5TexPack.cs: GT5 Recomp's texture tool. A console program the launcher's Mods page runs through
// GT5\scripts\texpack.ps1 (which builds it beside GT5Launcher.exe with the C# compiler that comes with Windows; nothing
// is downloaded). It only ever reads the textures THIS PC's game saved (GT5\textures\dump, PS3_TEX_DUMP=1) and the
// player's own pictures, and writes into GT5\textures\replace, GT5\liveries and GT5\themes. Nothing of the game is in
// it or in what it shares.
//
//   GT5TexPack make --scale 2|4 [--only all|world|cars|standard] [--upscaler builtin|esrgan] [--max 4096]
//                   [--pack "<name>"]        an HD pack of the saved textures, x2 or x4 (resumes where it stopped)
//   GT5TexPack estimate [--only ...]        what x2 and x4 would take on disk and in video memory
//   GT5TexPack sample --out <dir> [--scale 2] [--count 8]   some of the saved textures before and after, as pictures
//                                           (1a.png, 1b.png, ...; from the pack where there is one), for the launcher
//   GT5TexPack mend                         puts the packs in use right that a version before "GT5TexPack 4" made: only what that made
//                                           wrong is taken out and made again (the launcher runs it by itself)
//   GT5TexPack remove --pack "<name>"       takes out a pack this tool made (only one with its pack.txt)
//   GT5TexPack livery-new --name <n> [--minutes 15] [--car <id>] [--scale 2]
//                                           templates to paint over: the textures saved last (or one car's)
//   GT5TexPack livery-make                  every livery in GT5\liveries into the pack "(Liveries made here)"
//   GT5TexPack livery-zip --name <n> --out <zip>    a livery's own pictures (never the game's) as a zip
//   GT5TexPack livery-install <zip>         a shared livery, then livery-make
//   GT5TexPack theme-install <zip> | theme-remove --name <n> | theme-list
//   GT5TexPack selftest [--keep <dir>]      makes test textures of its own and checks every step
// Common: --gt5 <GT5 folder> (default: the GT5 folder beside this exe), --tex <textures folder> (PS3_TEX_DIR).
// Progress: "GT5_ADD <phase> <percent> <words>" lines (GT5\scripts\addon_common.ps1). Exit code 0 done, 1 failed,
// 2 nothing to do.
//
// The built-in upscaler (no download, the same result on every PC): Lanczos-3 resampling that knows whether the
// texture tiles (each edge wraps round when the opposite edges match, else is held), edges followed along their
// direction (no stairs), no ringing (every new texel is held between the four source texels around it), a little
// detail put back on brightness (held the same way), rough surfaces given finer grain of their own kind,
// normal maps made unit length again, cut-out alpha (fences, trees) kept crisp and as dense far away as the game's own,
// the black of fully clear DXT1 texels not bled into the edges. A car's alpha is a number (how strongly the surface
// mirrors) and stays one; what is 8 texels thin or less, or says where the sun falls on a track, is a table the game looks up and is never made bigger. DXT textures stay DXT: BC1 for DXT1, BC3 for
// DXT3 and DXT5, with every mip level. Real-ESRGAN (ncnn Vulkan, the player fetches it: add_esrgan.ps1) can do the
// colour of the colour textures instead; alpha, normal maps and texel-addressed textures always go the built-in way.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;

namespace GT5Tex
{
    static class Program
    {
        static int Main(string[] args)
        {
            CultureInfo.DefaultThreadCurrentCulture = CultureInfo.InvariantCulture;
            Thread.CurrentThread.CurrentCulture = CultureInfo.InvariantCulture;
            try { return Cli.Run(args); }
            catch (Exception e)
            {
                Console.WriteLine("Stopped: " + e.Message);
                Console.WriteLine(e.StackTrace);
                Say.Add("fail", -1, "Stopped: " + Say.Short(e.Message));
                return 1;
            }
        }
    }

    // ---- progress lines -----------------------------------------------------------------------------------------
    static class Say
    {
        public static void Add(string phase, double pct, string words)
        {
            string p = pct < 0 ? "-" : ((int)Math.Min(100, Math.Floor(pct))).ToString(CultureInfo.InvariantCulture);
            Console.WriteLine("GT5_ADD " + phase + " " + p + " " + words);
        }
        public static string Short(string s) { s = (s ?? "").Replace('\r', ' ').Replace('\n', ' '); return s.Length > 90 ? s.Substring(0, 90) : s; }
        public static string MB(double bytes)
        {
            if (bytes >= 1024.0 * 1024 * 1024) return (bytes / (1024.0 * 1024 * 1024)).ToString("0.0") + " GB";
            return Math.Max(1, Math.Round(bytes / (1024.0 * 1024))).ToString("0") + " MB";
        }
    }

    // ---- the folders ----------------------------------------------------------------------------------------------
    sealed class Dirs
    {
        public string Gt5, Tex, Dump, Replace, Off, Liveries, Themes, Deps;
        public static Dirs From(Args a)
        {
            var d = new Dirs();
            string g = a.Get("gt5", "");
            if (g == "")
            {
                string here = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\');
                g = Directory.Exists(Path.Combine(here, "GT5")) ? Path.Combine(here, "GT5") : here;
            }
            d.Gt5 = Path.GetFullPath(g);
            string t = a.Get("tex", "");
            d.Tex = t == "" ? Path.Combine(d.Gt5, "textures") : (Path.IsPathRooted(t) ? t : Path.Combine(d.Gt5, t));
            d.Dump = Path.Combine(d.Tex, "dump");
            d.Replace = Path.Combine(d.Tex, "replace");
            d.Off = Path.Combine(d.Tex, "off");
            d.Liveries = Path.Combine(d.Gt5, "liveries");
            d.Themes = Path.Combine(d.Gt5, "themes");
            d.Deps = Path.Combine(d.Gt5, "deps");
            return d;
        }
    }

    sealed class Args
    {
        public readonly List<string> Free = new List<string>();
        readonly Dictionary<string, string> named = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        public Args(string[] a, int from)
        {
            for (int i = from; i < a.Length; i++)
            {
                if (a[i].StartsWith("--"))
                {
                    string k = a[i].Substring(2);
                    if (i + 1 < a.Length && !a[i + 1].StartsWith("--")) { named[k] = a[i + 1]; i++; }
                    else named[k] = "1";
                }
                else Free.Add(a[i]);
            }
        }
        public string Get(string k, string def) { string v; return named.TryGetValue(k, out v) ? v : def; }
        public int Int(string k, int def) { int v; return int.TryParse(Get(k, ""), out v) ? v : def; }
        public bool Has(string k) { return named.ContainsKey(k); }
    }

    static class Cli
    {
        public static int Run(string[] args)
        {
            if (args.Length == 0) { Console.WriteLine("GT5TexPack: make | estimate | remove | livery-new | livery-make | livery-zip | livery-install | theme-install | theme-remove | theme-list | selftest"); return 2; }
            var a = new Args(args, 1);
            var d = Dirs.From(a);
            long tf;   // [hunt] --test-free <bytes>: the drive is taken to have this much free (tests of a full drive)
            if (a.Has("test-free") && long.TryParse(a.Get("test-free", ""), out tf)) Files.TestFree = tf;
            switch (args[0].ToLowerInvariant())
            {
                case "make": return PackMaker.Make(d, a);
                case "estimate": return PackMaker.Estimate(d, a);
                case "sample": return Sample.Make(d, a);
                case "mend": return Mend.Run(d, a);
                case "remove": return PackMaker.Remove(d, a);
                case "livery-new": return Liveries.New(d, a);
                case "livery-make": return Liveries.Make(d, a);
                case "livery-zip": return Liveries.Zip(d, a);
                case "livery-install": return Liveries.Install(d, a);
                case "theme-install": return Themes.Install(d, a);
                case "theme-remove": return Themes.Remove(d, a);
                case "theme-list": return Themes.List(d);
                case "selftest": return SelfTest.Run(a);
                case "topng":   // a texture's top level as a PNG, to look at: topng <file.dds|png> <out.png>
                    {
                        int w, h, f;
                        var p = Pic.Load(a.Free[0], out w, out h, out f);
                        Pic.SavePng(a.Free[1], p, w, h);
                        return 0;
                    }
                case "testdump":   // test textures of its own in dump\, as the game names them: testdump --size 1024 --fmt dxt5 --count 4
                    {
                        int n = a.Int("size", 1024), c = a.Int("count", 1);
                        string fmt = a.Get("fmt", "dxt5");
                        Directory.CreateDirectory(d.Dump);
                        if (a.Has("from"))      // a picture of one's own as if the game had saved it: testdump --from <png> --fmt dxt1
                        {
                            int w, h, k; var p = Pic.Load(a.Get("from", ""), out w, out h, out k); int f = fmt == "dxt1" ? Pic.BC1 : Pic.BC3; ulong hash = 14695981039346656037UL; foreach (byte b in p) hash = (hash ^ b) * 1099511628211UL;
                            Pic.SaveDds(Path.Combine(d.Dump, hash.ToString("X16") + "_" + w + "x" + h + "_" + fmt + ".dds"), new List<byte[]> { Bc.Encode(p, w, h, f) }, w, h, f); return 0;
                        }
                        for (int i = 0; i < c; i++)
                        {
                            int seed = i;
                            var p = new byte[n * n * 4];
                            for (int y = 0; y < n; y++)
                                for (int x = 0; x < n; x++)
                                {
                                    int q = (y * n + x) * 4;
                                    double v = Math.Sin((x + seed * 13) * 0.07) * Math.Cos(y * 0.05) + 0.3 * Math.Sin((x ^ y) * 0.3);
                                    p[q] = (byte)Math.Max(0, Math.Min(255, 128 + 90 * v)); p[q + 1] = (byte)((x * 255) / n); p[q + 2] = (byte)((y * 255) / n);
                                    p[q + 3] = (byte)(fmt == "dxt1" ? 255 : (x + y) * 255 / (2 * n));
                                }
                            string hash = (0xA000000000000000UL + (ulong)n * 1000 + (ulong)i + (fmt == "dxt1" ? 500UL : 0UL)).ToString("X16");
                            int f = fmt == "dxt1" ? Pic.BC1 : Pic.BC3;
                            Pic.SaveDds(Path.Combine(d.Dump, hash + "_" + n + "x" + n + "_" + fmt + ".dds"), new List<byte[]> { Bc.Encode(p, n, n, f) }, n, n, f);
                        }
                        return 0;
                    }
                case "upscale":   // one picture through the built-in upscaler, to look at: upscale <in> <out.png> --scale 4
                    {
                        int w, h, f;
                        var p = Pic.Load(a.Free[0], out w, out h, out f);
                        int s = a.Int("scale", 2);
                        var o = Up.Builtin(p, w, h, s, Kind.Tiles(p, w, h, true), Kind.Tiles(p, w, h, false), Kind.Normal(p, w, h), Kind.Alpha(p, w, h, a.Has("car")), f != Pic.RGBA, !a.Has("nodetail"));
                        Pic.SavePng(a.Free[1], o, w * s, h * s);
                        return 0;
                    }
                default: Console.WriteLine("Unknown command " + args[0]); return 1;
            }
        }
    }

    // ---- one saved texture: <16 hex>_<w>x<h>_<format>[_rect].dds|png -------------------------------------------------
    sealed class Src
    {
        public string Hash, Fmt, Path, Name;
        public int W, H;
        public bool Rect, Dds;
        public long Bytes;
        public DateTime Time;
        static readonly Regex NameRx = new Regex(@"^([0-9A-Fa-f]{16})_(\d+)x(\d+)_([A-Za-z0-9]+)(_rect)?\.(dds|png)$", RegexOptions.IgnoreCase);
        public static Src Parse(FileInfo f)
        {
            var m = NameRx.Match(f.Name);
            if (!m.Success) return null;
            var s = new Src();
            s.Hash = m.Groups[1].Value.ToUpperInvariant();
            s.W = int.Parse(m.Groups[2].Value); s.H = int.Parse(m.Groups[3].Value);
            s.Fmt = m.Groups[4].Value.ToLowerInvariant();
            s.Rect = m.Groups[5].Success;
            s.Dds = m.Groups[6].Value.ToLowerInvariant() == "dds";
            s.Path = f.FullName; s.Name = f.Name; s.Bytes = f.Length; s.Time = f.LastWriteTimeUtc;
            return s;
        }
        public static List<Src> All(string dump)
        {
            var l = new List<Src>();
            if (!Directory.Exists(dump)) return l;
            foreach (var f in new DirectoryInfo(dump).GetFiles())
            {
                var s = Parse(f);
                if (s != null) l.Add(s);
            }
            l.Sort(delegate (Src x, Src y) { return string.CompareOrdinal(x.Name, y.Name); });
            return l;
        }
        // DXT1 -> 1, DXT3/DXT5 -> 3, anything else (written as a PNG by the game) -> 0
        public int Bc { get { return !Dds ? 0 : Fmt == "dxt1" ? 1 : 3; } }
    }

    // ---- reading and writing pictures ------------------------------------------------------------------------------
    static class Pic
    {
        public const int RGBA = 0, BC1 = 1, BC2 = 2, BC3 = 3;

        static uint Rd32(byte[] b, int o) { return (uint)(b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)); }
        static uint Four(char a, char b, char c, char d) { return (uint)a | ((uint)b << 8) | ((uint)c << 16) | ((uint)d << 24); }

        // The top level of a DDS (DXT1/3/5 or 32-bit) or a PNG, as RGBA8. fmt: what the file holds (RGBA, BC1, BC2, BC3).
        public static byte[] Load(string path, out int w, out int h, out int fmt)
        {
            if (path.EndsWith(".dds", StringComparison.OrdinalIgnoreCase)) return LoadDds(File.ReadAllBytes(path), out w, out h, out fmt);
            fmt = RGBA;
            return LoadPng(path, out w, out h);
        }

        public static byte[] LoadDds(byte[] b, out int w, out int h, out int fmt)
        {
            w = h = 0; fmt = RGBA;
            if (b.Length < 128 || Rd32(b, 0) != Four('D', 'D', 'S', ' ') || Rd32(b, 4) != 124) throw new InvalidDataException("not a DDS file");
            h = (int)Rd32(b, 12); w = (int)Rd32(b, 16);
            uint pff = Rd32(b, 80), cc = Rd32(b, 84), bits = Rd32(b, 88), rm = Rd32(b, 92), am = Rd32(b, 104);
            int off = 128;
            if (w < 1 || h < 1 || w > 16384 || h > 16384) throw new InvalidDataException("a DDS of an odd size");
            if ((pff & 4) != 0 && cc == Four('D', 'X', '1', '0'))
            {
                if (b.Length < 148) throw new InvalidDataException("a cut-off DDS");
                uint dxgi = Rd32(b, 128); off = 148;
                if (dxgi == 71 || dxgi == 72) fmt = BC1;
                else if (dxgi == 74 || dxgi == 75) fmt = BC2;
                else if (dxgi == 77 || dxgi == 78) fmt = BC3;
                else if (dxgi == 28 || dxgi == 29 || dxgi == 87 || dxgi == 91)
                {
                    if (off + (long)w * h * 4 > b.Length) throw new InvalidDataException("a cut-off DDS");   // [hunt] was read past its end
                    var o = new byte[w * h * 4];
                    Buffer.BlockCopy(b, off, o, 0, o.Length);
                    if (dxgi == 87 || dxgi == 91) for (int i = 0; i < o.Length; i += 4) { byte t = o[i]; o[i] = o[i + 2]; o[i + 2] = t; }
                    return o;
                }
                else throw new InvalidDataException("a DDS format this tool doesn't read");
            }
            else if ((pff & 4) != 0)
            {
                if (cc == Four('D', 'X', 'T', '1')) fmt = BC1;
                else if (cc == Four('D', 'X', 'T', '2') || cc == Four('D', 'X', 'T', '3')) fmt = BC2;
                else if (cc == Four('D', 'X', 'T', '4') || cc == Four('D', 'X', 'T', '5')) fmt = BC3;
                else throw new InvalidDataException("a DDS compression this tool doesn't read");
            }
            else if ((pff & 0x40) != 0 && (bits == 32 || bits == 24))
            {
                int bpp = (int)bits / 8;
                if (off + (long)w * h * bpp > b.Length) throw new InvalidDataException("a cut-off DDS");   // [hunt] was read past its end
                bool swap = rm == 0x00FF0000u, noA = (pff & 1) == 0 || am == 0 || bits == 24;
                var o = new byte[w * h * 4];
                for (int i = 0; i < w * h; i++)
                {
                    int s = off + i * bpp;
                    o[i * 4] = swap ? b[s + 2] : b[s]; o[i * 4 + 1] = b[s + 1]; o[i * 4 + 2] = swap ? b[s] : b[s + 2];
                    o[i * 4 + 3] = noA ? (byte)255 : b[s + 3];
                }
                return o;
            }
            else throw new InvalidDataException("a DDS pixel format this tool doesn't read");
            int bs = fmt == BC1 ? 8 : 16;
            long need = (long)((w + 3) / 4) * ((h + 3) / 4) * bs;
            if (off + need > b.Length) throw new InvalidDataException("a cut-off DDS");
            return Bc.Decode(b, off, w, h, fmt);
        }

        // [hunt] The largest side read: a Real-ESRGAN picture of an 8192 texture's half is (4096 + 16) x 4 = 16448.
        public const int MaxSide = 16448;

        // maxSide: a picture with a longer side is refused from its header, before anything is decoded (a livery picture
        // from someone else of 30000 x 30000 was decoded whole: out of memory).
        public static byte[] LoadPng(string path, out int w, out int h, int maxSide = MaxSide)
        {
            using (var fs = File.OpenRead(path))
            using (var img = Image.FromStream(fs, false, false))
            {
                if (img is Metafile) throw new InvalidDataException("a drawing (EMF/WMF), not a picture");
                if (img.Width < 1 || img.Height < 1 || img.Width > maxSide || img.Height > maxSide)
                    throw new InvalidDataException("it is " + img.Width + "x" + img.Height + ": pictures up to " + maxSide + " a side are read");
                // The values as the file has them. Drawing it (below) multiplies the colour by the alpha and back: under an alpha of 0
                // the colour was gone, and the tables that colour a car's paint (64x4, alpha 0) came out all black.
                var b = img as Bitmap;
                if (b != null && b.PixelFormat == PixelFormat.Format32bppArgb) { w = b.Width; h = b.Height; return FromBitmap(b); }
                return Draw(img, out w, out h);
            }
        }

        static byte[] Draw(Image img, out int w, out int h)
        {
            using (var bmp = new Bitmap(img.Width, img.Height, PixelFormat.Format32bppArgb))
            {
                using (var g = Graphics.FromImage(bmp))
                {
                    g.CompositingMode = System.Drawing.Drawing2D.CompositingMode.SourceCopy;
                    g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.NearestNeighbor;
                    g.DrawImage(img, new Rectangle(0, 0, img.Width, img.Height), 0, 0, img.Width, img.Height, GraphicsUnit.Pixel);
                }
                w = bmp.Width; h = bmp.Height;
                return FromBitmap(bmp);
            }
        }

        static byte[] FromBitmap(Bitmap bmp)
        {
            int w = bmp.Width, h = bmp.Height;
            var d = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            var o = new byte[w * h * 4];
            var row = new byte[w * 4];
            for (int y = 0; y < h; y++)
            {
                Marshal.Copy(new IntPtr(d.Scan0.ToInt64() + (long)y * d.Stride), row, 0, w * 4);
                for (int x = 0; x < w; x++)
                {
                    int i = x * 4, j = (y * w + x) * 4;
                    o[j] = row[i + 2]; o[j + 1] = row[i + 1]; o[j + 2] = row[i]; o[j + 3] = row[i + 3];
                }
            }
            bmp.UnlockBits(d);
            return o;
        }

        public static void SavePng(string path, byte[] rgba, int w, int h)
        {
            using (var bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb))
            {
                var d = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
                var row = new byte[w * 4];
                for (int y = 0; y < h; y++)
                {
                    for (int x = 0; x < w; x++)
                    {
                        int i = x * 4, j = (y * w + x) * 4;
                        row[i] = rgba[j + 2]; row[i + 1] = rgba[j + 1]; row[i + 2] = rgba[j]; row[i + 3] = rgba[j + 3];
                    }
                    Marshal.Copy(row, 0, new IntPtr(d.Scan0.ToInt64() + (long)y * d.Stride), w * 4);
                }
                bmp.UnlockBits(d);
                string tmp = path + ".tmp";
                bmp.Save(tmp, ImageFormat.Png);
                Files.Replace(tmp, path);
            }
        }

        // A DDS of BC1 or BC3 levels (each level's blocks, top first), as the port's loader reads it (rsx_texpack.c).
        public static void SaveDds(string path, List<byte[]> levels, int w, int h, int fmt)
        {
            var hd = new uint[32];
            hd[0] = Four('D', 'D', 'S', ' '); hd[1] = 124;
            hd[2] = 0x1u | 0x2u | 0x4u | 0x1000u | 0x80000u | (levels.Count > 1 ? 0x20000u : 0u);
            hd[3] = (uint)h; hd[4] = (uint)w; hd[5] = (uint)levels[0].Length; hd[7] = (uint)levels.Count;
            hd[19] = 32; hd[20] = 0x4u; hd[21] = fmt == BC1 ? Four('D', 'X', 'T', '1') : Four('D', 'X', 'T', '5');
            hd[27] = 0x1000u | (levels.Count > 1 ? 0x8u | 0x400000u : 0u);
            string tmp = path + ".tmp";
            using (var fs = new FileStream(tmp, FileMode.Create, FileAccess.Write))
            using (var bw = new BinaryWriter(fs))
            {
                foreach (uint v in hd) bw.Write(v);
                foreach (var l in levels) bw.Write(l);
            }
            Files.Replace(tmp, path);
        }
    }

    static class Files
    {
        public static void Replace(string tmp, string path)
        {
            if (File.Exists(path)) File.Delete(path);
            File.Move(tmp, path);
        }
        public static void DeleteTmp(string dir)
        {
            if (!Directory.Exists(dir)) return;
            foreach (var f in Directory.GetFiles(dir, "*.tmp")) { try { File.Delete(f); } catch { } }
        }
        // A name for a folder: letters, digits, space, - _ . ( ) only.
        public static string Clean(string s)
        {
            var sb = new StringBuilder();
            foreach (char c in (s ?? "").Trim())
                if (char.IsLetterOrDigit(c) || c == ' ' || c == '-' || c == '_' || c == '.' || c == '(' || c == ')') sb.Append(c);
            string r = sb.ToString().Trim();
            if (r.Length > 60) r = r.Substring(0, 60);
            // [hunt] No dot or space at the end (also after the cut): Windows drops them, so ". ." (from a theme.json
            // or livery.json) named the themes or liveries folder itself. And no device name (CON, NUL ...).
            r = r.TrimEnd(' ', '.');
            return Device(r) ? "_" + r : r;
        }
        // [hunt] A name Windows takes as a device (CON, NUL, COM1, LPT1 ..., also with an ending: "con.png").
        static readonly HashSet<string> Devices = new HashSet<string>(new[] { "CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$" }
            .Concat(Enumerable.Range(1, 9).SelectMany(i => new[] { "COM" + i, "LPT" + i }))
            .Concat(new[] { "COM\u00B9", "COM\u00B2", "COM\u00B3", "LPT\u00B9", "LPT\u00B2", "LPT\u00B3" }), StringComparer.OrdinalIgnoreCase);
        public static bool Device(string name)
        {
            string stem = (name ?? "").Split('.')[0].TrimEnd(' ');
            return Devices.Contains(stem);
        }
        // [hunt] The lines of a text file the game may have open for writing: it keeps owners.txt open while it saves
        // textures, and File.ReadAllLines (which lets no one else write) then failed with "being used by another
        // process", so New livery, Make and the estimate stopped while the game ran.
        public static string[] SharedLines(string path)
        {
            using (var fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            using (var r = new StreamReader(fs, Encoding.UTF8, true))
            {
                var l = new List<string>();
                string s;
                while ((s = r.ReadLine()) != null) l.Add(s);
                return l.ToArray();
            }
        }
        // [hunt] Free bytes on the drive a path is on; -1 when it can't be told (a network path). TestFree: the selftest's.
        public static long TestFree = -2;
        public static long FreeBytes(string path)
        {
            if (TestFree != -2) return TestFree;
            try
            {
                string root = Path.GetPathRoot(Path.GetFullPath(path));
                if (string.IsNullOrEmpty(root) || root.StartsWith("\\\\")) return -1;
                return new DriveInfo(root).AvailableFreeSpace;
            }
            catch { return -1; }
        }
        public static long DirBytes(string dir)
        {
            long n = 0;
            if (!Directory.Exists(dir)) return 0;
            foreach (var f in new DirectoryInfo(dir).GetFiles("*", SearchOption.AllDirectories)) n += f.Length;
            return n;
        }
    }

    // ---- BC1 / BC3: decoding (exactly as the port's loader and the graphics card do) and encoding ---------------------
    static class Bc
    {
        static void Colours(byte[] b, int o, byte[,] col, bool bc1)
        {
            int c0 = b[o] | (b[o + 1] << 8), c1 = b[o + 2] | (b[o + 3] << 8);
            for (int i = 0; i < 2; i++)
            {
                int c = i == 0 ? c0 : c1;
                col[i, 0] = (byte)(((c >> 11) & 31) * 255 / 31);
                col[i, 1] = (byte)(((c >> 5) & 63) * 255 / 63);
                col[i, 2] = (byte)((c & 31) * 255 / 31);
                col[i, 3] = 255;
            }
            if (c0 > c1 || !bc1)
            {
                for (int k = 0; k < 3; k++)
                {
                    col[2, k] = (byte)((2 * col[0, k] + col[1, k] + 1) / 3);
                    col[3, k] = (byte)((col[0, k] + 2 * col[1, k] + 1) / 3);
                }
                col[2, 3] = col[3, 3] = 255;
            }
            else
            {
                for (int k = 0; k < 3; k++) col[2, k] = (byte)((col[0, k] + col[1, k] + 1) / 2);
                col[2, 3] = 255;
                col[3, 0] = col[3, 1] = col[3, 2] = 0; col[3, 3] = 0;
            }
        }

        public static byte[] Decode(byte[] src, int off, int w, int h, int fmt)
        {
            var o = new byte[w * h * 4];
            int bw = (w + 3) / 4, bh = (h + 3) / 4, bs = fmt == Pic.BC1 ? 8 : 16;
            Parallel.For(0, bh, delegate (int by)
            {
                var col = new byte[4, 4];
                var alpha = new byte[16];
                var a = new byte[8];
                for (int bx = 0; bx < bw; bx++)
                {
                    int b = off + (by * bw + bx) * bs;
                    int cb = fmt == Pic.BC1 ? b : b + 8;
                    Colours(src, cb, col, fmt == Pic.BC1);
                    uint idx = (uint)(src[cb + 4] | (src[cb + 5] << 8) | (src[cb + 6] << 16) | (src[cb + 7] << 24));
                    if (fmt == Pic.BC2)
                        for (int i = 0; i < 16; i++) alpha[i] = (byte)(((src[b + i / 2] >> ((i & 1) * 4)) & 15) * 17);
                    else if (fmt == Pic.BC3)
                    {
                        a[0] = src[b]; a[1] = src[b + 1];
                        if (a[0] > a[1]) for (int i = 1; i < 7; i++) a[i + 1] = (byte)(((7 - i) * a[0] + i * a[1] + 3) / 7);
                        else { for (int i = 1; i < 5; i++) a[i + 1] = (byte)(((5 - i) * a[0] + i * a[1] + 2) / 5); a[6] = 0; a[7] = 255; }
                        ulong bits = 0;
                        for (int i = 0; i < 6; i++) bits |= (ulong)src[b + 2 + i] << (8 * i);
                        for (int i = 0; i < 16; i++) alpha[i] = a[(int)((bits >> (3 * i)) & 7)];
                    }
                    for (int py = 0; py < 4; py++)
                        for (int px = 0; px < 4; px++)
                        {
                            int x = bx * 4 + px, y = by * 4 + py;
                            if (x >= w || y >= h) continue;
                            int i = py * 4 + px, c = (int)((idx >> (2 * i)) & 3), p = (y * w + x) * 4;
                            o[p] = col[c, 0]; o[p + 1] = col[c, 1]; o[p + 2] = col[c, 2];
                            o[p + 3] = fmt == Pic.BC1 ? col[c, 3] : alpha[i];
                        }
                }
            });
            return o;
        }

        // Encoding. Colour: the block's main axis (covariance, power iteration), ends along it, then two rounds of
        // least squares for the ends given the picks, 5:6:5 ends rounded, picks by the nearest colour (brightness-
        // weighted distance). BC1 with clear texels uses its 3-colour mode (index 3 = clear). Alpha (BC3): the 8-step
        // and the 6-step mode (with exact 0 and 255), the closer one. Deterministic: no randomness, no threads inside a block.
        static readonly float[] Wt = { 0.299f * 3, 0.587f * 3, 0.114f * 3 };

        public static byte[] Encode(byte[] rgba, int w, int h, int fmt)
        {
            int bw = (w + 3) / 4, bh = (h + 3) / 4, bs = fmt == Pic.BC1 ? 8 : 16;
            var o = new byte[bw * bh * bs];
            Parallel.For(0, bh, delegate (int by)
            {
                var px = new float[16 * 4];
                var ab = new byte[16];
                for (int bx = 0; bx < bw; bx++)
                {
                    bool clear = false;
                    for (int py = 0; py < 4; py++)
                        for (int qx = 0; qx < 4; qx++)
                        {
                            int x = Math.Min(w - 1, bx * 4 + qx), y = Math.Min(h - 1, by * 4 + py);
                            int p = (y * w + x) * 4, i = (py * 4 + qx) * 4;
                            px[i] = rgba[p]; px[i + 1] = rgba[p + 1]; px[i + 2] = rgba[p + 2]; px[i + 3] = rgba[p + 3];
                            ab[py * 4 + qx] = rgba[p + 3];
                            if (rgba[p + 3] < 128) clear = true;
                        }
                    int b = (by * bw + bx) * bs;
                    if (fmt == Pic.BC1) ColourBlock(px, clear, o, b);
                    else { AlphaBlock(ab, o, b); ColourBlock(px, false, o, b + 8); }
                }
            });
            return o;
        }

        static int To565(float r, float g, float b)
        {
            int R = (int)Math.Round(Clamp(r, 0, 255) * 31 / 255.0), G = (int)Math.Round(Clamp(g, 0, 255) * 63 / 255.0), B = (int)Math.Round(Clamp(b, 0, 255) * 31 / 255.0);
            return (R << 11) | (G << 5) | B;
        }
        static void From565(int c, float[] o, int at)
        {
            o[at] = ((c >> 11) & 31) * 255 / 31; o[at + 1] = ((c >> 5) & 63) * 255 / 63; o[at + 2] = (c & 31) * 255 / 31;
        }
        static float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

        static void ColourBlock(float[] px, bool punch, byte[] o, int at)
        {
            // The texels that count: all, or the opaque ones in 3-colour mode.
            float mr = 0, mg = 0, mb = 0; int n = 0;
            for (int i = 0; i < 16; i++)
            {
                if (punch && px[i * 4 + 3] < 128) continue;
                mr += px[i * 4]; mg += px[i * 4 + 1]; mb += px[i * 4 + 2]; n++;
            }
            if (n == 0)
            {   // all clear: colour 0 <= colour 1 (both black), every index 3
                o[at] = o[at + 1] = o[at + 2] = o[at + 3] = 0; o[at + 4] = o[at + 5] = o[at + 6] = o[at + 7] = 0xFF;
                return;
            }
            mr /= n; mg /= n; mb /= n;
            float cxx = 0, cxy = 0, cxz = 0, cyy = 0, cyz = 0, czz = 0;
            float lo = float.MaxValue, hi = float.MinValue;
            for (int i = 0; i < 16; i++)
            {
                if (punch && px[i * 4 + 3] < 128) continue;
                float r = px[i * 4] - mr, g = px[i * 4 + 1] - mg, bb = px[i * 4 + 2] - mb;
                cxx += r * r; cxy += r * g; cxz += r * bb; cyy += g * g; cyz += g * bb; czz += bb * bb;
            }
            float vx = 1, vy = 1, vz = 1;
            for (int it = 0; it < 8; it++)
            {
                float nx = cxx * vx + cxy * vy + cxz * vz, ny = cxy * vx + cyy * vy + cyz * vz, nz = cxz * vx + cyz * vy + czz * vz;
                float len = (float)Math.Sqrt(nx * nx + ny * ny + nz * nz);
                if (len < 1e-6f) { vx = 0.57735f; vy = 0.57735f; vz = 0.57735f; break; }
                vx = nx / len; vy = ny / len; vz = nz / len;
            }
            for (int i = 0; i < 16; i++)
            {
                if (punch && px[i * 4 + 3] < 128) continue;
                float t = (px[i * 4] - mr) * vx + (px[i * 4 + 1] - mg) * vy + (px[i * 4 + 2] - mb) * vz;
                if (t < lo) lo = t; if (t > hi) hi = t;
            }
            var e = new float[6] { mr + vx * hi, mg + vy * hi, mb + vz * hi, mr + vx * lo, mg + vy * lo, mb + vz * lo };
            int steps = punch ? 3 : 4;
            var idx = new int[16];
            var pal = new float[12];
            // Least squares for the two ends given the picks, twice.
            for (int round = 0; round < 2; round++)
            {
                Palette(e, steps, pal);
                Pick(px, pal, steps, punch, idx);
                float aa = 0, ab = 0, bb2 = 0; var ax = new float[3]; var bx2 = new float[3];
                for (int i = 0; i < 16; i++)
                {
                    if (punch && px[i * 4 + 3] < 128) continue;
                    float wa = Weight0(idx[i], steps), wb = 1 - wa;
                    aa += wa * wa; ab += wa * wb; bb2 += wb * wb;
                    for (int k = 0; k < 3; k++) { ax[k] += wa * px[i * 4 + k]; bx2[k] += wb * px[i * 4 + k]; }
                }
                float det = aa * bb2 - ab * ab;
                if (Math.Abs(det) < 1e-6f) break;
                for (int k = 0; k < 3; k++)
                {
                    e[k] = Clamp((ax[k] * bb2 - bx2[k] * ab) / det, 0, 255);
                    e[3 + k] = Clamp((bx2[k] * aa - ax[k] * ab) / det, 0, 255);
                }
            }
            int c0 = To565(e[0], e[1], e[2]), c1 = To565(e[3], e[4], e[5]);
            // 4-colour mode needs c0 > c1, 3-colour mode c0 <= c1: swap the ends (the picks are made again below).
            if (!punch && c0 < c1) { int t = c0; c0 = c1; c1 = t; }
            if (punch && c0 > c1) { int t = c0; c0 = c1; c1 = t; }
            var q = new float[6];
            From565(c0, q, 0); From565(c1, q, 3);
            uint bits = 0;
            if (!punch && c0 == c1) bits = 0;   // one colour: every pick 0
            else
            {
                Palette(q, steps, pal);
                Pick(px, pal, steps, punch, idx);
                for (int i = 0; i < 16; i++) bits |= (uint)idx[i] << (2 * i);
            }
            if (!punch) Plain(px, mr, mg, mb, q, idx, c0 == c1, ref c0, ref c1, ref bits);
            if (punch && c0 == c1)
            {   // 3-colour mode with equal ends: picks 0 or 3 (clear)
                bits = 0;
                for (int i = 0; i < 16; i++) if (px[i * 4 + 3] < 128) bits |= 3u << (2 * i);
            }
            o[at] = (byte)c0; o[at + 1] = (byte)(c0 >> 8); o[at + 2] = (byte)c1; o[at + 3] = (byte)(c1 >> 8);
            o[at + 4] = (byte)bits; o[at + 5] = (byte)(bits >> 8); o[at + 6] = (byte)(bits >> 16); o[at + 7] = (byte)(bits >> 24);
        }

        // A block of (almost) one colour: the ends come in steps of 8, but the mix of two of them, two thirds and one, comes within 1 or 2
        // of any value. The game's own files do that; without it a plain dark 12 became 8.
        static readonly byte[] One5 = One(31), One6 = One(63);
        static byte[] One(int top)
        {
            var t = new byte[512];
            for (int v = 0; v < 256; v++)
            {
                int best = int.MaxValue;
                for (int a = 0; a <= top; a++)
                    for (int b = 0; b <= top; b++)
                    {
                        int e = Math.Abs((2 * (a * 255 / top) + b * 255 / top + 1) / 3 - v) * 256 + Math.Abs(a - b);
                        if (e < best) { best = e; t[v * 2] = (byte)a; t[v * 2 + 1] = (byte)b; }
                    }
            }
            return t;
        }
        static void Plain(float[] px, float r, float g, float b, float[] ends, int[] idx, bool one, ref int c0, ref int c1, ref uint bits)
        {
            float hi = 0;
            for (int i = 0; i < 16; i++) { float d = px[i * 4] - r, e = px[i * 4 + 1] - g, f = px[i * 4 + 2] - b; float m = Math.Max(Math.Abs(d), Math.Max(Math.Abs(e), Math.Abs(f))); if (m > hi) hi = m; }
            if (hi > 6) return;
            int R = Math.Min(255, (int)(r + 0.5f)) * 2, G = Math.Min(255, (int)(g + 0.5f)) * 2, B = Math.Min(255, (int)(b + 0.5f)) * 2;
            int d0 = One5[R] << 11 | One6[G] << 5 | One5[B], d1 = One5[R + 1] << 11 | One6[G + 1] << 5 | One5[B + 1];
            var q = new float[6]; From565(d0, q, 0); From565(d1, q, 3);
            float was = 0, now = 0;
            for (int i = 0; i < 16; i++)
                for (int k = 0; k < 3; k++)
                {
                    float w = one ? 1 : Weight0(idx[i], 4), a = ends[k] * w + ends[3 + k] * (1 - w) - px[i * 4 + k], n = (2 * q[k] + q[3 + k]) / 3 - px[i * 4 + k];
                    was += a * a * Wt[k]; now += n * n * Wt[k];
                }
            if (now >= was) return;
            if (d0 == d1) { c0 = c1 = d0; bits = 0; }
            else if (d0 > d1) { c0 = d0; c1 = d1; bits = 0xAAAAAAAA; }        // every pick 2: two thirds of end 0
            else { c0 = d1; c1 = d0; bits = 0xFFFFFFFF; }                       // the ends the other way round: every pick 3
        }

        // Palette index -> share of end 0 (4-colour: 0 1 2/3 1/3; 3-colour: 0 1 1/2).
        static float Weight0(int i, int steps)
        {
            if (steps == 4) return i == 0 ? 1f : i == 1 ? 0f : i == 2 ? 2f / 3 : 1f / 3;
            return i == 0 ? 1f : i == 1 ? 0f : 0.5f;
        }
        static void Palette(float[] e, int steps, float[] pal)
        {
            for (int i = 0; i < steps; i++)
            {
                float w0 = Weight0(i, steps);
                for (int k = 0; k < 3; k++) pal[i * 3 + k] = e[k] * w0 + e[3 + k] * (1 - w0);
            }
        }
        static void Pick(float[] px, float[] pal, int steps, bool punch, int[] idx)
        {
            for (int i = 0; i < 16; i++)
            {
                if (punch && px[i * 4 + 3] < 128) { idx[i] = 3; continue; }
                int best = 0; float bd = float.MaxValue;
                for (int c = 0; c < steps; c++)
                {
                    float dr = px[i * 4] - pal[c * 3], dg = px[i * 4 + 1] - pal[c * 3 + 1], db = px[i * 4 + 2] - pal[c * 3 + 2];
                    float d = dr * dr * Wt[0] + dg * dg * Wt[1] + db * db * Wt[2];
                    if (d < bd) { bd = d; best = c; }
                }
                idx[i] = best;
            }
        }

        static void AlphaBlock(byte[] a, byte[] o, int at)
        {
            int mn = 255, mx = 0, imn = 255, imx = 0;
            for (int i = 0; i < 16; i++)
            {
                mn = Math.Min(mn, a[i]); mx = Math.Max(mx, a[i]);
                if (a[i] != 0 && a[i] != 255) { imn = Math.Min(imn, a[i]); imx = Math.Max(imx, a[i]); }
            }
            var p8 = new int[8]; var i8 = new int[16];
            p8[0] = mx; p8[1] = mn;
            for (int i = 1; i < 7; i++) p8[i + 1] = ((7 - i) * mx + i * mn + 3) / 7;
            int e8 = Fit(a, p8, i8);
            // 6-step: ends inside, 0 and 255 exact (a0 <= a1)
            int[] p6 = null, i6 = null; int e6 = int.MaxValue;
            if (imn <= imx && (mn == 0 || mx == 255))
            {
                p6 = new int[8]; i6 = new int[16];
                p6[0] = imn; p6[1] = imx;
                for (int i = 1; i < 5; i++) p6[i + 1] = ((5 - i) * imn + i * imx + 2) / 5;
                p6[6] = 0; p6[7] = 255;
                e6 = Fit(a, p6, i6);
            }
            int[] p = p8, ix = i8;
            if (e6 < e8) { p = p6; ix = i6; }
            if (p == p8 && mx == mn) { for (int i = 0; i < 16; i++) ix[i] = 0; }
            o[at] = (byte)p[0]; o[at + 1] = (byte)p[1];
            ulong bits = 0;
            for (int i = 0; i < 16; i++) bits |= (ulong)ix[i] << (3 * i);
            for (int i = 0; i < 6; i++) o[at + 2 + i] = (byte)(bits >> (8 * i));
        }
        static int Fit(byte[] a, int[] pal, int[] idx)
        {
            int err = 0;
            for (int i = 0; i < 16; i++)
            {
                int best = 0, bd = int.MaxValue;
                // 255 only for 255, unless everything else is far off: on a car 254 mirrors most and 255 not at all.
                for (int c = 0; c < 8; c++) { int d = Math.Abs(a[i] - pal[c]) + ((a[i] == 255) == (pal[c] == 255) ? 0 : 12); if (d < bd) { bd = d; best = c; } }
                idx[i] = best; err += bd * bd;
            }
            return err;
        }
    }

    // ---- what a texture is -----------------------------------------------------------------------------------------
    static class Kind
    {
        // Does the texture tile along x (horiz) or y? Its opposite edges match about as well as neighbouring texels do.
        public static bool Tiles(byte[] p, int w, int h, bool horiz)
        {
            int n = horiz ? h : w, len = horiz ? w : h;
            if (len < 8) return true;
            double edge = 0, inner = 0; int ni = 0;
            for (int k = 0; k < n; k++)
            {
                int a = horiz ? (k * w) * 4 : k * 4, b = horiz ? (k * w + w - 1) * 4 : ((h - 1) * w + k) * 4;
                edge += Diff(p, a, b);
                for (int s = 1; s < len - 1; s += Math.Max(1, len / 8))
                {
                    int c = horiz ? (k * w + s) * 4 : (s * w + k) * 4, d = horiz ? (k * w + s + 1) * 4 : ((s + 1) * w + k) * 4;
                    inner += Diff(p, c, d); ni++;
                }
            }
            edge /= n; inner /= Math.Max(1, ni);
            return edge <= inner * 1.5 + 2.0;
        }
        static double Diff(byte[] p, int a, int b)
        {
            return (Math.Abs(p[a] - p[b]) + Math.Abs(p[a + 1] - p[b + 1]) + Math.Abs(p[a + 2] - p[b + 2]) + Math.Abs(p[a + 3] - p[b + 3])) / 4.0;
        }

        // A normal map: almost every texel's (2c - 1) has a length near 1, one channel (whichever the game keeps the
        // "out of the surface" part in: the file holds the channels as the game stores them) is high on average and
        // the other two lie around the middle and vary. (A light grey, 208 208 208, has that length too, and so has an orange.)
        public static bool Normal(byte[] p, int w, int h) { return Normal(p, w, h, true); }
        // middle false: the rule up to "GT5TexPack 2", which took such plain colours for one and bent them.
        public static bool Normal(byte[] p, int w, int h, bool middle)
        {
            long ok = 0, n = 0; var sum = new double[3]; var dev = new double[3];
            int step = Math.Max(1, (w * h) / 4096);
            for (int i = 0; i < w * h; i += step)
            {
                double x = p[i * 4] / 127.5 - 1, y = p[i * 4 + 1] / 127.5 - 1, z = p[i * 4 + 2] / 127.5 - 1;
                double l = Math.Sqrt(x * x + y * y + z * z);
                if (Math.Abs(l - 1) < 0.15) ok++;
                sum[0] += p[i * 4]; sum[1] += p[i * 4 + 1]; sum[2] += p[i * 4 + 2];
                dev[0] += Math.Abs(x); dev[1] += Math.Abs(y); dev[2] += Math.Abs(z);
                n++;
            }
            if (n == 0 || ok < n * 0.92) return false;
            int up = sum[0] >= sum[1] && sum[0] >= sum[2] ? 0 : sum[1] >= sum[2] ? 1 : 2;
            double others = 0; for (int c = 0; c < 3; c++) if (c != up) { others += dev[c]; if (middle && Math.Abs(sum[c] / n - 127.5) > 40) return false; }
            return sum[up] / n > 190 && others / n > 0.02;
        }

        // A texture of packed data rather than a picture (a normal map kept in two channels, a mask): two of its
        // colour channels never change. Brightness detail would bend its values, so it gets none.
        public static bool Data(byte[] p, int w, int h)
        {
            int still = 0;
            for (int c = 0; c < 3; c++)
            {
                int lo = 255, hi = 0, step = Math.Max(1, (w * h) / 8192);
                for (int i = 0; i < w * h; i += step) { int v = p[i * 4 + c]; if (v < lo) lo = v; if (v > hi) hi = v; }
                if (hi - lo <= 4) still++;
            }
            return still >= 2;
        }

        // 0 no alpha (all 255), 1 cut-out (a fence, a tree: 0 or 255 all over but at the edges), 2 anything else: kept as it is.
        // car: never a cut-out. A car's alpha is a number the game reads: how strongly the surface mirrors, where 254 is almost all
        // and 255 is not at all, so a value may be smoothed over but never pushed to an end.
        public static int Alpha(byte[] p, int w, int h, bool car) { return Alpha(p, w, h, car, 255); }
        // solid: from which alpha on a texel is all there.
        static int Alpha(byte[] p, int w, int h, bool car, int solid)
        {
            long all = (long)w * h, full = 0, opaque = 0, clear = 0, inner = 0;
            for (long i = 0; i < all; i++) { byte a = p[i * 4 + 3]; if (a == 255) full++; if (a >= solid) opaque++; else if (a < 2) clear++; }
            if (full == all) return 0;
            if (car || clear < all / 50 || opaque < all / 50 || all - opaque - clear > all / 5) return 2;
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                {
                    bool edge = false;      // (or an end itself)
                    for (int j = -1; j <= 1 && !edge; j++)
                        for (int i = -1; i <= 1 && !edge; i++) { byte a = p[(Math.Max(0, Math.Min(h - 1, y + j)) * w + Math.Max(0, Math.Min(w - 1, x + i))) * 4 + 3]; edge = a >= solid || a < 2; }
                    if (!edge) inner++;
                }
            return inner <= all / 100 ? 1 : 2;
        }
        // Leaves drawn at 244 to 254: a cut-out for the smaller levels only (they thinned out far away). At its own size every value stays,
        // because "not a car's" is never sure: several cars on the screen at once, and the game says of none whose the texture is.
        public static bool Leaves(byte[] p, int w, int h, bool car) { return Alpha(p, w, h, car, 244) == 1; }

        // Too thin to be a picture: rows of numbers the game looks up (a paint's colours by angle: 64x4). Never made bigger.
        public static bool Table(int w, int h) { return Math.Min(w, h) <= 8; }

        // Where the sun falls on a track's road and walls, worked out beforehand: every stretch of ground has its piece of it, side by side
        // in any order, and the white square in the top right corner is for all that lies in the sun. Made bigger, the square took on the
        // black of the opposite edge (large straight-edged patches of road in the shade), and the smaller levels the game has for it aren't
        // plain averages, so they can't be made. Known by the corner and the black along the top (DXT only): that finds 2662 of the
        // 3476 on Europe 1.00's tracks and 4 of the 59995 other pictures of its tracks and cars, and those 4 are built the same way.
        public static bool Light(byte[] p, int w, int h, int white = 250)
        {
            if (w < 16 || h < 16) return false;
            int e = (w - 1) * 4, n = w * 7 / 8, black = 0;
            if (Math.Min(p[e], Math.Min(p[e + 1], p[e + 2])) < white) return false;
            for (int i = 0; i < n * 4; i += 4) if (Math.Max(p[i], Math.Max(p[i + 1], p[i + 2])) <= 12) black++;
            return black >= n * 0.9;
        }
        // Is it cut out where it is drawn smaller, too?
        public static bool Cut(byte[] p, int w, int h, int bc, bool car) { int a = Alpha(p, w, h, car); return a == 1 || bc == 1 && a != 0 || bc == 3 && a == 2 && Leaves(p, w, h, car); }

        // What versions up to "GT5TexPack 2" took the alpha for (Mend finds what they made wrong by it).
        public static int AlphaOf2(byte[] p, int w, int h)
        {
            long all = (long)w * h, opaque = 0, clear = 0, mid = 0;
            for (long i = 0; i < all; i++)
            {
                byte a = p[i * 4 + 3];
                if (a == 255) opaque++; else if (a < 26) clear++; else if (a > 229) opaque++; else mid++;
            }
            if (opaque == all) return 0;
            if (clear >= all / 50 && mid <= all / 5) return 1;
            return 2;
        }
    }

    // ---- the built-in upscaler ---------------------------------------------------------------------------------------
    static class Up
    {
        static double Lanczos(double x)
        {
            x = Math.Abs(x);
            if (x < 1e-9) return 1;
            if (x >= 3) return 0;
            double px = Math.PI * x;
            return 3 * Math.Sin(px) * Math.Sin(px / 3) / (px * px);
        }

        sealed class Taps { public int[] I; public float[] W; public int[] Lo, Hi; }

        // For each output position along an axis of n source texels made n*s: six source indices and weights, and the
        // two source texels around it (for the no-ringing hold).
        static Taps Make(int n, int s, bool wrap)
        {
            int m = n * s;
            var t = new Taps { I = new int[m * 6], W = new float[m * 6], Lo = new int[m], Hi = new int[m] };
            for (int o = 0; o < m; o++)
            {
                double x = (o + 0.5) / s - 0.5;
                int fl = (int)Math.Floor(x);
                double sum = 0;
                var ws = new double[6];
                for (int k = 0; k < 6; k++) { ws[k] = Lanczos(x - (fl - 2 + k)); sum += ws[k]; }
                for (int k = 0; k < 6; k++)
                {
                    t.I[o * 6 + k] = Edge(fl - 2 + k, n, wrap);
                    t.W[o * 6 + k] = (float)(ws[k] / sum);
                }
                t.Lo[o] = Edge(fl, n, wrap); t.Hi[o] = Edge(fl + 1, n, wrap);
            }
            return t;
        }
        static int Edge(int i, int n, bool wrap)
        {
            if (wrap) { i %= n; return i < 0 ? i + n : i; }
            return i < 0 ? 0 : i >= n ? n - 1 : i;
        }

        // src: RGBA8 w x h. Returns RGBA8 (w*s) x (h*s).
        public static byte[] Builtin(byte[] src, int w, int h, int s, bool wrapX, bool wrapY, bool normal, int alpha, bool bc, bool detail)
        {
            int W = w * s, H = h * s;
            var f = new float[w * h * 4];
            for (int i = 0; i < f.Length; i++) f[i] = src[i];
            // Clear and black at once: what is seen beside it isn't mixed with that black. A cut-out keeps the colour it is given
            // there (as far as the filter reaches), and so does a 32-bit one; anywhere else those texels stay as black as they were.
            bool[] empty = alpha != 0 && !normal ? Bleed(f, w, h) : null;
            if (bc && !normal) Deblock(f, w, h);
            var tx = Make(w, s, wrapX);
            var ty = Make(h, s, wrapY);
            Edges e = normal ? null : new Edges(f, w, h, wrapX, wrapY);
            var mid = new float[W * h * 4];
            Parallel.For(0, h, delegate (int y)
            {
                int row = y * w;
                for (int x = 0; x < W; x++)
                {
                    float r = 0, g = 0, b = 0, a = 0;
                    for (int k = 0; k < 6; k++)
                    {
                        int p = (row + tx.I[x * 6 + k]) * 4; float wt = tx.W[x * 6 + k];
                        r += f[p] * wt; g += f[p + 1] * wt; b += f[p + 2] * wt; a += f[p + 3] * wt;
                    }
                    int q = (y * W + x) * 4;
                    mid[q] = r; mid[q + 1] = g; mid[q + 2] = b; mid[q + 3] = a;
                }
            });
            var o = new float[W * H * 4];
            Parallel.For(0, H, delegate (int y)
            {
                for (int x = 0; x < W; x++)
                {
                    float r = 0, g = 0, b = 0, a = 0;
                    for (int k = 0; k < 6; k++)
                    {
                        int p = (ty.I[y * 6 + k] * W + x) * 4; float wt = ty.W[y * 6 + k];
                        r += mid[p] * wt; g += mid[p + 1] * wt; b += mid[p + 2] * wt; a += mid[p + 3] * wt;
                    }
                    int q = (y * W + x) * 4;
                    o[q] = r; o[q + 1] = g; o[q + 2] = b; o[q + 3] = a;
                }
            });
            mid = null;
            if (e != null) e.Along(o, f, w, h, s, W, H, wrapX, wrapY);
            Hold(o, f, w, W, H, tx, ty);
            if (detail && !normal)
            {
                Sharpen(o, W, H, s);
                Hold(o, f, w, W, H, tx, ty);
                e.Grain(o, w, h, s, W, H, wrapX, wrapY);
            }
            var outp = new byte[W * H * 4];
            Parallel.For(0, H, delegate (int y)
            {
                for (int x = 0; x < W; x++)
                {
                    int q = (y * W + x) * 4;
                    float r = o[q], g = o[q + 1], b = o[q + 2], a = o[q + 3];
                    if (normal)
                    {
                        double nx = r / 127.5 - 1, ny = g / 127.5 - 1, nz = b / 127.5 - 1, l = Math.Sqrt(nx * nx + ny * ny + nz * nz);
                        if (l > 1e-6) { r = (float)((nx / l + 1) * 127.5); g = (float)((ny / l + 1) * 127.5); b = (float)((nz / l + 1) * 127.5); }
                    }
                    // An edge from clear to solid stays one texel wide at the new size: all over in a cut-out, elsewhere only between
                    // texels that are exactly the one or the other.
                    if (alpha == 1 || alpha == 2 && Ends(src, w, tx, ty, x, y)) a = (a - 127.5f) * s + 127.5f;
                    if (alpha == 2 && bc && empty != null && empty[y / s * w + x / s]) r = g = b = 0;      // (not the 32-bit ones, the menus': a soft glow got a dark rim; MakeOne does it for a car's)
                    outp[q] = B8(r); outp[q + 1] = B8(g); outp[q + 2] = B8(b); outp[q + 3] = alpha == 0 ? (byte)255 : B8(a);
                }
            });
            return outp;
        }
        static byte B8(float v) { return (byte)(v <= 0 ? 0 : v >= 255 ? 255 : (int)(v + 0.5f)); }
        // The four texels around a new one: each of them 0 or 255?
        static bool Ends(byte[] src, int w, Taps tx, Taps ty, int x, int y)
        {
            int u = ty.Lo[y] * w, d = ty.Hi[y] * w, l = tx.Lo[x], r = tx.Hi[x];
            return End(src[(u + l) * 4 + 3]) && End(src[(u + r) * 4 + 3]) && End(src[(d + l) * 4 + 3]) && End(src[(d + r) * 4 + 3]);
        }
        static bool End(byte a) { return a == 0 || a == 255; }

        // What runs which way in the source: for each texel the direction of the edge through it (a structure tensor of the
        // brightness), how sure that is (0 noise, 1 a clean line), and how much fine detail there is around it.
        sealed class Edges
        {
            readonly float[] xx, xy, yy, fine, much, grain;
            public Edges(float[] f, int w, int h, bool wx, bool wy)
            {
                int n = w * h; var L = new float[n];
                for (int i = 0; i < n; i++) L[i] = 0.299f * f[i * 4] + 0.587f * f[i * 4 + 1] + 0.114f * f[i * 4 + 2] + 0.25f * f[i * 4 + 3];
                xx = new float[n]; xy = new float[n]; yy = new float[n];
                Parallel.For(0, h, delegate (int y)
                {
                    int u = Edge(y - 1, h, wy) * w, d = Edge(y + 1, h, wy) * w, m = y * w;
                    for (int x = 0; x < w; x++)
                    {
                        int l = Edge(x - 1, w, wx), r = Edge(x + 1, w, wx);
                        float gx = (L[m + r] - L[m + l]) * 2 + L[u + r] - L[u + l] + L[d + r] - L[d + l], gy = (L[d + x] - L[u + x]) * 2 + L[d + l] - L[u + l] + L[d + r] - L[u + r];
                        xx[m + x] = gx * gx; xy[m + x] = gx * gy; yy[m + x] = gy * gy;
                    }
                });
                xx = Blur(xx, w, h, 1.0, wx, wy); xy = Blur(xy, w, h, 1.0, wx, wy); yy = Blur(yy, w, h, 1.0, wx, wy);
                var low = Blur(L, w, h, 0.9, wx, wy); fine = new float[n]; var sq = new float[n];
                for (int i = 0; i < n; i++) { fine[i] = L[i] - low[i]; sq[i] = fine[i] * fine[i]; }
                sq = Blur(sq, w, h, 1.6, wx, wy);
                // Fine detail counts only where it is all around and about even: a line or a letter has still texels beside it, and
                // print is far harder than any surface.
                much = Least(sq, w, h, 4, wx, wy);
                var mean = Blur(sq, w, h, 3.0, wx, wy);
                for (int i = 0; i < n; i++)
                {
                    float even = (much[i] / Math.Max(mean[i], 1e-3f) - 0.08f) / 0.14f, hard = ((float)Math.Sqrt(mean[i]) - 20) / 10;
                    much[i] = (float)Math.Sqrt(much[i]) * Math.Max(0, Math.Min(1, even)) * (1 - Math.Max(0, Math.Min(1, hard)));
                }
                much = Blur(Least(much, w, h, 3, wx, wy), w, h, 1.5, wx, wy);                          // (and never a spot of it alone)
                // The grain to repeat: the fine detail made one strong, without the lines in it (the joints of a wall).
                grain = new float[n];
                for (int i = 0; i < n; i++)
                {
                    if (much[i] < 1.2f) continue; float dif = xx[i] - yy[i], sum = xx[i] + yy[i] + 1, line = ((float)Math.Sqrt(dif * dif + 4 * xy[i] * xy[i]) / sum - 0.45f) / 0.35f;
                    float v = fine[i] / (float)Math.Sqrt(mean[i]) * (1 - Math.Max(0, Math.Min(1, line))); grain[i] = v < -1.8f ? -1.8f : v > 1.8f ? 1.8f : v;
                }
            }
            static float[] Least(float[] a, int w, int h, int R, bool wx, bool wy)
            {
                var t = new float[a.Length]; var o = new float[a.Length];
                Parallel.For(0, h, delegate (int y) { for (int x = 0; x < w; x++) { float v = float.MaxValue; for (int k = -R; k <= R; k++) v = Math.Min(v, a[y * w + Edge(x + k, w, wx)]); t[y * w + x] = v; } });
                Parallel.For(0, h, delegate (int y) { for (int x = 0; x < w; x++) { float v = float.MaxValue; for (int k = -R; k <= R; k++) v = Math.Min(v, t[Edge(y + k, h, wy) * w + x]); o[y * w + x] = v; } });
                return o;
            }
            static float[] Blur(float[] a, int w, int h, double sig, bool wx, bool wy)
            {
                int r = (int)Math.Ceiling(sig * 2.5); var k = new float[2 * r + 1]; float ks = 0;
                for (int i = -r; i <= r; i++) { k[i + r] = (float)Math.Exp(-(i * i) / (2 * sig * sig)); ks += k[i + r]; }
                for (int i = 0; i < k.Length; i++) k[i] /= ks;
                var t = new float[a.Length]; var o = new float[a.Length];
                Parallel.For(0, h, delegate (int y) { for (int x = 0; x < w; x++) { float v = 0; for (int j = -r; j <= r; j++) v += a[y * w + Edge(x + j, w, wx)] * k[j + r]; t[y * w + x] = v; } });
                Parallel.For(0, h, delegate (int y) { for (int x = 0; x < w; x++) { float v = 0; for (int j = -r; j <= r; j++) v += t[Edge(y + j, h, wy) * w + x] * k[j + r]; o[y * w + x] = v; } });
                return o;
            }
            static readonly float[] Sharp = Table();
            static float[] Table() { var t = new float[769]; for (int i = 0; i < 769; i++) t[i] = (float)Lanczos(i / 256.0); return t; }
            static float At(float[] a, int w, int i00, int i10, int i01, int i11, float fx, float fy)
            {
                return (a[i00] * (1 - fx) + a[i10] * fx) * (1 - fy) + (a[i01] * (1 - fx) + a[i11] * fx) * fy;
            }

            // On a clean edge the new texel is taken from the source texels along it, not from a square around it: no stairs.
            public void Along(float[] o, float[] f, int w, int h, int s, int W, int H, bool wx, bool wy)
            {
                Parallel.For(0, H, delegate (int Y)
                {
                    float sy = (Y + 0.5f) / s - 0.5f; int y0 = (int)Math.Floor(sy); float fy = sy - y0; int ya = Edge(y0, h, wy) * w, yb = Edge(y0 + 1, h, wy) * w;
                    for (int X = 0; X < W; X++)
                    {
                        float sx = (X + 0.5f) / s - 0.5f; int x0 = (int)Math.Floor(sx); float fx = sx - x0; int xa = Edge(x0, w, wx), xb = Edge(x0 + 1, w, wx);
                        float a = At(xx, w, ya + xa, ya + xb, yb + xa, yb + xb, fx, fy), b = At(xy, w, ya + xa, ya + xb, yb + xa, yb + xb, fx, fy), c = At(yy, w, ya + xa, ya + xb, yb + xa, yb + xb, fx, fy);
                        float half = (a - c) * 0.5f, root = (float)Math.Sqrt(half * half + b * b), sum = a + c;
                        if (sum < 900) continue;                                        // (nearly) flat
                        float sure = 2 * root / sum; sure = (sure - 0.55f) / 0.35f; if (sure <= 0) continue; if (sure > 1) sure = 1;
                        // the direction across the edge: the tensor's larger one
                        double th = 0.5 * Math.Atan2(2 * b, a - c); float cx = (float)Math.Cos(th), cy = (float)Math.Sin(th);
                        float r = 0, g = 0, bl = 0, al = 0, ws = 0;
                        for (int j = -2; j <= 3; j++)
                        {
                            int row = Edge(y0 + j, h, wy) * w; float dy = j - fy;
                            for (int i = -2; i <= 3; i++)
                            {
                                float dx = i - fx, u = dx * cx + dy * cy, v = -dx * cy + dy * cx; u = Math.Abs(u); v = Math.Abs(v);
                                if (u >= 3 || v >= 2) continue;
                                float vv = v / 2, wv = 1 - vv * vv; wv *= wv;                         // along: wide and smooth
                                float wt = Sharp[(int)(u * 256)] * wv;                               // across: as sharp as the square one
                                int p = (row + Edge(x0 + i, w, wx)) * 4;
                                r += f[p] * wt; g += f[p + 1] * wt; bl += f[p + 2] * wt; al += f[p + 3] * wt; ws += wt;
                            }
                        }
                        if (ws < 0.2f) continue;
                        int q = (Y * W + X) * 4; float k = sure / ws, m = 1 - sure;
                        o[q] = o[q] * m + r * k; o[q + 1] = o[q + 1] * m + g * k; o[q + 2] = o[q + 2] * m + bl * k; o[q + 3] = o[q + 3] * m + al * k;
                    }
                });
            }

            // Rough surfaces (asphalt, grass, gravel, cloth) look soft made bigger: the finest detail of such a texture is repeated
            // one size smaller, as such surfaces have it, as strong as the place has detail of its own. Nothing on lines, letters
            // and plain paint.
            public void Grain(float[] o, int w, int h, int s, int W, int H, bool wx, bool wy)
            {
                Parallel.For(0, H, delegate (int Y)
                {
                    float sy = (Y + 0.5f) / s - 0.5f; int y0 = (int)Math.Floor(sy); float fy = sy - y0; int ya = Edge(y0, h, wy) * w, yb = Edge(y0 + 1, h, wy) * w;
                    for (int X = 0; X < W; X++)
                    {
                        float sx = (X + 0.5f) / s - 0.5f; int x0 = (int)Math.Floor(sx); float fx = sx - x0; int xa = Edge(x0, w, wx), xb = Edge(x0 + 1, w, wx);
                        float here = At(much, w, ya + xa, ya + xb, yb + xa, yb + xb, fx, fy) - 1.2f;
                        if (here <= 0) continue;
                        float d = Of(X + w / 3, Y + h / 5, w, h, wx, wy) * 1.3f;
                        if (s == 4) d = d * 0.75f + Mid(X + w / 2 + 1, Y + h / 3, w, h, wx, wy) * 1.3f;
                        d *= Math.Min(here * 1.8f, 20);
                        int q = (Y * W + X) * 4; o[q] += d; o[q + 1] += d; o[q + 2] += d;
                    }
                });
            }
            // At a texel; a texture that doesn't tile is mirrored at its edges.
            float Of(int x, int y, int w, int h, bool wx, bool wy) { return grain[Fold(y, h, wy) * w + Fold(x, w, wx)]; }
            float Mid(int x, int y, int w, int h, bool wx, bool wy)
            {
                int a = x >> 1, b = y >> 1; float fx = (x & 1) * 0.5f, fy = (y & 1) * 0.5f;
                return (Of(a, b, w, h, wx, wy) * (1 - fx) + Of(a + 1, b, w, h, wx, wy) * fx) * (1 - fy) + (Of(a, b + 1, w, h, wx, wy) * (1 - fx) + Of(a + 1, b + 1, w, h, wx, wy) * fx) * fy;
            }
            static int Fold(int i, int n, bool wrap) { if (wrap) return i % n; i %= 2 * n; return i < n ? i : 2 * n - 1 - i; }
        }

        // No ringing: each new texel is held between the smallest and largest of the four source texels around it.
        static void Hold(float[] o, float[] f, int w, int W, int H, Taps tx, Taps ty)
        {
            Parallel.For(0, H, delegate (int y)
            {
                int y0 = ty.Lo[y] * w, y1 = ty.Hi[y] * w;
                for (int x = 0; x < W; x++)
                {
                    int a = (y0 + tx.Lo[x]) * 4, b = (y0 + tx.Hi[x]) * 4, c = (y1 + tx.Lo[x]) * 4, d = (y1 + tx.Hi[x]) * 4, q = (y * W + x) * 4;
                    for (int k = 0; k < 4; k++)
                    {
                        float lo = Math.Min(Math.Min(f[a + k], f[b + k]), Math.Min(f[c + k], f[d + k]));
                        float hi = Math.Max(Math.Max(f[a + k], f[b + k]), Math.Max(f[c + k], f[d + k]));
                        float v = o[q + k];
                        o[q + k] = v < lo ? lo : v > hi ? hi : v;
                    }
                }
            });
        }

        // Detail: brightness minus a blur of it (about one source texel wide), added to the colour; Hold keeps it from overshooting.
        static void Sharpen(float[] o, int W, int H, int s)
        {
            var L = new float[W * H];
            for (int i = 0; i < W * H; i++) L[i] = 0.299f * o[i * 4] + 0.587f * o[i * 4 + 1] + 0.114f * o[i * 4 + 2];
            int r = s;
            double sig = 0.6 * s;
            var k = new float[2 * r + 1]; float ks = 0;
            for (int i = -r; i <= r; i++) { k[i + r] = (float)Math.Exp(-(i * i) / (2 * sig * sig)); ks += k[i + r]; }
            for (int i = 0; i < k.Length; i++) k[i] /= ks;
            var t = new float[W * H];
            Parallel.For(0, H, delegate (int y)
            {
                for (int x = 0; x < W; x++)
                {
                    float v = 0;
                    for (int j = -r; j <= r; j++) v += L[y * W + Math.Min(W - 1, Math.Max(0, x + j))] * k[j + r];
                    t[y * W + x] = v;
                }
            });
            Parallel.For(0, H, delegate (int y)
            {
                for (int x = 0; x < W; x++)
                {
                    float v = 0;
                    for (int j = -r; j <= r; j++) v += t[Math.Min(H - 1, Math.Max(0, y + j)) * W + x] * k[j + r];
                    float d = (L[y * W + x] - v) * 1.0f;
                    int q = (y * W + x) * 4;
                    o[q] += d; o[q + 1] += d; o[q + 2] += d;
                }
            });
        }

        // Fully clear black texels (DXT1's clear colour) take the colour of the texels next to them, so filtering
        // doesn't pull black into a cut-out's edge. Only texels that are clear AND black, and only as far as the filter reaches: on a
        // car such a place can be a black surface that mirrors. Returns which they were, null for none.
        static bool[] Bleed(float[] f, int w, int h)
        {
            var empty = new bool[w * h];
            int left = 0;
            for (int i = 0; i < w * h; i++)
                if (f[i * 4 + 3] < 1 && f[i * 4] < 1 && f[i * 4 + 1] < 1 && f[i * 4 + 2] < 1) { empty[i] = true; left++; }
            if (left == 0 || left == w * h) return null;
            var were = (bool[])empty.Clone();
            for (int round = 0; round < 3 && left > 0; round++)
            {
                var fill = new List<int>();
                var col = new List<float>();
                for (int y = 0; y < h; y++)
                    for (int x = 0; x < w; x++)
                    {
                        int i = y * w + x;
                        if (!empty[i]) continue;
                        float r = 0, g = 0, b = 0; int n = 0;
                        for (int dy = -1; dy <= 1; dy++)
                            for (int dx = -1; dx <= 1; dx++)
                            {
                                int xx = x + dx, yy = y + dy;
                                if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                                int j = yy * w + xx;
                                if (empty[j]) continue;
                                r += f[j * 4]; g += f[j * 4 + 1]; b += f[j * 4 + 2]; n++;
                            }
                        if (n == 0) continue;
                        fill.Add(i); col.Add(r / n); col.Add(g / n); col.Add(b / n);
                    }
                if (fill.Count == 0) break;
                for (int k = 0; k < fill.Count; k++)
                {
                    int i = fill[k];
                    f[i * 4] = col[k * 3]; f[i * 4 + 1] = col[k * 3 + 1]; f[i * 4 + 2] = col[k * 3 + 2];
                    empty[i] = false; left--;
                }
            }
            return were;
        }

        // DXT's 4x4 blocks: a step across a block's edge that is small (under 6 of 255 in every channel) and has smooth
        // texels on both sides is shared out over the two texels at the edge. Large steps (real edges) stay.
        static void Deblock(float[] f, int w, int h)
        {
            for (int pass = 0; pass < 2; pass++)
            {
                bool horiz = pass == 0;
                int n = horiz ? h : w, len = horiz ? w : h;
                for (int k = 0; k < n; k++)
                    for (int e = 4; e < len - 1; e += 4)
                    {
                        int a = Px(horiz, k, e - 2, w), b = Px(horiz, k, e - 1, w), c = Px(horiz, k, e, w), d = Px(horiz, k, e + 1, w);
                        bool small = true;
                        for (int ch = 0; ch < 3; ch++)
                        {
                            float step = f[c + ch] - f[b + ch];
                            if (Math.Abs(step) > 6 || Math.Abs(f[b + ch] - f[a + ch]) > 3 || Math.Abs(f[d + ch] - f[c + ch]) > 3) { small = false; break; }
                        }
                        if (!small) continue;
                        for (int ch = 0; ch < 3; ch++)
                        {
                            float step = f[c + ch] - f[b + ch];
                            f[b + ch] += step / 4; f[c + ch] -= step / 4;
                        }
                    }
            }
        }
        static int Px(bool horiz, int k, int i, int w) { return (horiz ? k * w + i : i * w + k) * 4; }

        // Plain 2x2 averages: Real-ESRGAN's x4 made into x2.
        public static byte[] Half(byte[] p, int w, int h)
        {
            int W = w / 2, H = h / 2;
            var o = new byte[W * H * 4];
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++)
                    for (int k = 0; k < 4; k++)
                        o[(y * W + x) * 4 + k] = (byte)((p[((2 * y) * w + 2 * x) * 4 + k] + p[((2 * y) * w + 2 * x + 1) * 4 + k] + p[((2 * y + 1) * w + 2 * x) * 4 + k] + p[((2 * y + 1) * w + 2 * x + 1) * 4 + k] + 2) >> 2);
            return o;
        }
    }

    // ---- before and after, to look at ---------------------------------------------------------------------------------
    static class Sample
    {
        const int CW = 128, CH = 72, OW = 1024, OH = 576;      // so many texels of a texture, on a picture of this size
        sealed class One { public Src S; public int X, Y; public double Score, R, G, B; }

        public static int Make(Dirs d, Args a)
        {
            string dir = a.Get("out", ""); int count = Math.Max(1, Math.Min(20, a.Int("count", 8))), scale = a.Int("scale", 2) == 4 ? 4 : 2;
            if (dir == "") { Console.WriteLine("--out <folder> is missing"); return 1; }
            int rect, small, other; var all = PackMaker.Pick(d, "world", Owners.Load(d), out rect, out small, out other);
            all.RemoveAll(delegate (Src s) { return s.W < CW || s.H < CW || s.W > 2048 || s.H > 2048; });
            // The pack that is in use: what it holds is shown as it is there.
            string pack = null; foreach (int k in new[] { scale, 6 - scale }) if (pack == null && File.Exists(Path.Combine(d.Replace, PackMaker.PackName(k), "pack.txt"))) pack = Path.Combine(d.Replace, PackMaker.PackName(k));
            string key = PackMaker.Tool + " " + all.Count + " " + scale + " " + count + " " + (pack == null ? "-" : Path.GetFileName(pack) + " " + new FileInfo(Path.Combine(pack, "pack.txt")).Length), note = Path.Combine(dir, "sample.txt");
            if (File.Exists(note)) { var was = File.ReadAllLines(note); if (was.Length > 1 && was[0] == key) { Console.WriteLine("the same as before: " + was[1]); return was[1] == "0" ? 2 : 0; } }
            Directory.CreateDirectory(dir); foreach (var f in Directory.GetFiles(dir, "*.png")) if (System.Text.RegularExpressions.Regex.IsMatch(Path.GetFileName(f), "^[0-9]+[ab]\\.png$")) File.Delete(f);
            all.Sort(delegate (Src x, Src y) { return string.CompareOrdinal(x.Hash, y.Hash); });
            var good = new List<One>(); int step = Math.Max(1, all.Count / 240);
            for (int i = 0; i < all.Count; i += step) { try { var o = Look(all[i]); if (o != null) good.Add(o); } catch (Exception) { } }
            good.Sort(delegate (One x, One y) { return y.Score.CompareTo(x.Score); });
            var man = pack == null ? null : PackMaker.Done(pack); int n = 0; var took = new List<One>();
            // The most detailed ones, no two of about the same colour while there are others.
            for (int near = 26; near >= 0 && n < count; near -= 13)
                foreach (var o in good)
                {
                    if (n >= count) break; if (took.Contains(o)) continue;
                    bool like = false; foreach (var t in took) if (Math.Abs(t.R - o.R) + Math.Abs(t.G - o.G) + Math.Abs(t.B - o.B) < near) like = true; if (like) continue;
                    try
                    {
                        int w, h, f; var p = Pic.Load(o.S.Path, out w, out h, out f); byte[] q = null; int W = 0, H = 0, F; string file;
                        if (man != null && man.TryGetValue(o.S.Hash, out file) && PackMaker.OwnFile(pack, file) != null && File.Exists(PackMaker.OwnFile(pack, file))) q = Pic.Load(PackMaker.OwnFile(pack, file), out W, out H, out F);
                        if (q == null) { W = w * scale; H = h * scale; q = Up.Builtin(p, w, h, scale, Kind.Tiles(p, w, h, true), Kind.Tiles(p, w, h, false), false, Kind.Alpha(p, w, h, false), o.S.Dds, true); }
                        n++; took.Add(o); Pic.SavePng(Path.Combine(dir, n + "a.png"), Cut(p, w, h, o.X, o.Y, 1), OW, OH); Pic.SavePng(Path.Combine(dir, n + "b.png"), Cut(q, W, H, o.X, o.Y, (double)W / w), OW, OH);
                    }
                    catch (Exception e) { Console.WriteLine(o.S.Name + ": " + e.Message); }
                }
            File.WriteAllText(note, key + "\r\n" + n + "\r\n"); Console.WriteLine(n + " of " + all.Count + " textures as pictures in " + dir); return n == 0 ? 2 : 0;
        }
        // A texture worth looking at, and the place in it with the most to see; null for data, plain ones and cut-outs.
        static One Look(Src s)
        {
            int w, h, f; var p = Pic.Load(s.Path, out w, out h, out f); if (Kind.Normal(p, w, h) || Kind.Data(p, w, h) || s.Dds && Kind.Light(p, w, h) || Kind.Alpha(p, w, h, false) == 1) return null;
            One best = null; int nx = Math.Max(1, (w - CW) / 64 + 1), ny = Math.Max(1, (h - CH) / 48 + 1);
            for (int j = 0; j < ny; j++)
                for (int i = 0; i < nx; i++)
                {
                    int x0 = nx == 1 ? 0 : i * (w - CW) / (nx - 1), y0 = ny == 1 ? 0 : j * (h - CH) / (ny - 1); double g = 0, r = 0, gr = 0, b = 0, sat = 0; int n = 0;
                    for (int y = y0; y < y0 + CH - 1; y += 2)
                        for (int x = x0; x < x0 + CW - 1; x += 2)
                        {
                            int q = (y * w + x) * 4, e = q + 4, u = q + w * 4; n++; r += p[q]; gr += p[q + 1]; b += p[q + 2];
                            sat += Math.Max(p[q], Math.Max(p[q + 1], p[q + 2])) - Math.Min(p[q], Math.Min(p[q + 1], p[q + 2]));
                            g += Math.Abs(p[q] - p[e]) + Math.Abs(p[q + 1] - p[e + 1]) + Math.Abs(p[q] - p[u]) + Math.Abs(p[q + 1] - p[u + 1]);
                        }
                    r /= n; gr /= n; b /= n; double light = (r + gr + b) / 3, v = Math.Min(g / n / 4, 14) * (1 + Math.Min(sat / n, 70) / 70) * (light < 30 ? light / 30 : light > 215 ? 0.5 : 1);
                    if (best == null || v > best.Score) best = new One { S = s, X = x0, Y = y0, Score = v, R = r, G = gr, B = b };
                }
            return best != null && best.Score > 1.5 ? best : null;
        }
        // The place at x, y (in the game's texels), smoothed as the game smooths a texture close up.
        static byte[] Cut(byte[] p, int w, int h, int x0, int y0, double k)
        {
            var o = new byte[OW * OH * 4];
            Parallel.For(0, OH, delegate (int y)
            {
                for (int x = 0; x < OW; x++)
                {
                    double sx = (x0 + (x + 0.5) * CW / OW) * k - 0.5, sy = (y0 + (y + 0.5) * CH / OH) * k - 0.5; int xa = (int)Math.Floor(sx), ya = (int)Math.Floor(sy); double fx = sx - xa, fy = sy - ya;
                    int x1 = Math.Min(w - 1, Math.Max(0, xa + 1)), y1 = Math.Min(h - 1, Math.Max(0, ya + 1)); xa = Math.Min(w - 1, Math.Max(0, xa)); ya = Math.Min(h - 1, Math.Max(0, ya)); int q = (y * OW + x) * 4;
                    for (int c = 0; c < 3; c++) o[q + c] = (byte)((p[(ya * w + xa) * 4 + c] * (1 - fx) + p[(ya * w + x1) * 4 + c] * fx) * (1 - fy) + (p[(y1 * w + xa) * 4 + c] * (1 - fx) + p[(y1 * w + x1) * 4 + c] * fx) * fy + 0.5);
                    o[q + 3] = 255;
                }
            });
            return o;
        }
    }

    // ---- mip levels ----------------------------------------------------------------------------------------------------
    static class Mips
    {
        // Every level below the top, by 2x2 averages (the last row or column again for an odd size), as the port makes
        // them for a file without, and as the game's own are. The alpha of a cut-out too: it used to be pushed until the share at half alpha
        // was that of the top, which for something nearly solid means down to half, and the game asks some rails and signs for 200 or 239 of 255:
        // they were gone a few metres away.
        public static List<byte[]> Chain(byte[] top, int w, int h, bool cutout, out List<int[]> sizes)
        {
            var l = new List<byte[]> { top };
            sizes = new List<int[]> { new[] { w, h } };
            byte[] prev = top; int pw = w, ph = h;
            while ((pw > 1 || ph > 1) && l.Count < 15)
            {
                int mw = Math.Max(1, pw / 2), mh = Math.Max(1, ph / 2);
                var cur = new byte[mw * mh * 4];
                for (int y = 0; y < mh; y++)
                {
                    int y0 = Math.Min(ph - 1, y * 2), y1 = Math.Min(ph - 1, y * 2 + 1);
                    for (int x = 0; x < mw; x++)
                    {
                        int x0 = Math.Min(pw - 1, x * 2), x1 = Math.Min(pw - 1, x * 2 + 1);
                        int a = (y0 * pw + x0) * 4, b = (y0 * pw + x1) * 4, c = (y1 * pw + x0) * 4, d = (y1 * pw + x1) * 4, o = (y * mw + x) * 4;
                        for (int k = 0; k < 4; k++) cur[o + k] = (byte)((prev[a + k] + prev[b + k] + prev[c + k] + prev[d + k] + 2) >> 2);
                        // (a clear texel of a cut-out is of no colour: the black there made fences and trees dark far away)
                        int wa = prev[a + 3], wb = prev[b + 3], wc = prev[c + 3], wd = prev[d + 3], all = wa + wb + wc + wd;
                        if (cutout && all > 0 && all < 1020) for (int k = 0; k < 3; k++) cur[o + k] = (byte)((prev[a + k] * wa + prev[b + k] * wb + prev[c + k] * wc + prev[d + k] * wd + all / 2) / all);
                    }
                }
                l.Add(cur); sizes.Add(new[] { mw, mh });
                prev = cur; pw = mw; ph = mh;
            }
            return l;
        }
        // The levels as a DDS gets them. A DXT1 texel is there or not: in a smaller level from an average of 80 of 255 on, which comes closest to the
        // game's own (351 of its cut-outs, 1807 levels: 6.8 points of a hundred off, 9.8 when the share of the top was kept).
        public static List<byte[]> ForDds(byte[] top, int w, int h, int fmt, bool cutout, out List<int[]> sizes)
        {
            var l = Chain(top, w, h, cutout, out sizes);
            if (cutout && fmt == Pic.BC1) foreach (var p in l.Skip(1)) for (int k = 3; k < p.Length; k += 4) p[k] = p[k] >= 80 ? (byte)255 : (byte)0;
            return l;
        }
    }

    // ---- which textures belong to cars (owners.txt, written by the game while it saves textures) ----------------------
    // GT5\textures\dump\owners.txt, from the game (GT5\src\gt5_texcars.cpp): "T <hash> <car id> <part>" for a texture saved
    // while one car (and no track, no menu pack) was being loaded, "P <car id>" for a car the game loaded an interior
    // of (a premium car). The install's file lists (GT5\scratch\shader_keys\volume_*.txt, the shader pass) also name every
    // /car/interior/<id>: those cars are premium too. A car with neither is a standard (GT4-era) car.
    sealed class Owners
    {
        public readonly Dictionary<string, string> Car = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        public readonly HashSet<string> Premium = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        public bool PremiumListKnown;
        public static Owners Load(Dirs d)
        {
            var o = new Owners();
            string f = Path.Combine(d.Dump, "owners.txt");
            if (File.Exists(f))
                foreach (var line in Files.SharedLines(f))
                {
                    var t = line.Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                    if (t.Length >= 3 && t[0] == "T" && t[1].Length == 16) o.Car[t[1]] = t[2];
                    else if (t.Length >= 2 && t[0] == "P") o.Premium.Add(t[1]);
                }
            foreach (var name in new[] { "volume_found.txt", "volume_read.txt" })
            {
                string v = Path.Combine(d.Gt5, "scratch", "shader_keys", name);
                if (!File.Exists(v)) continue;
                foreach (var line in Files.SharedLines(v))
                    if (line.StartsWith("/car/interior/")) { o.Premium.Add(line.Substring(14).Trim()); o.PremiumListKnown = true; }
            }
            return o;
        }
        public bool IsCar(string hash) { return Car.ContainsKey(hash); }
        public bool IsStandard(string hash)
        {
            string id;
            if (!Car.TryGetValue(hash, out id)) return false;
            return !Premium.Contains(id);
        }
        public bool CanTellStandard { get { return Car.Count > 0 && (PremiumListKnown || Premium.Count > 0); } }
    }

    // ---- the HD pack maker ------------------------------------------------------------------------------------------------
    static class PackMaker
    {
        public const string Tool = "GT5TexPack 4";      // 3: right alpha and tables, 4: right smaller levels, no light tables; a pack of 1 to 3 is put right by Mend, not made anew

        public static string PackName(int scale) { return "HD pack x" + scale; }

        // The saved textures this pack would make bigger, and why the others are left.
        public static List<Src> Pick(Dirs d, string only, Owners own, out int rect, out int small, out int other)
        {
            rect = small = other = 0;
            var l = new List<Src>();
            foreach (var s in Src.All(d.Dump))
            {
                if (s.Rect) { rect++; continue; }                       // read by texel: only its own size works
                if (s.W < 16 && s.H < 16 || Kind.Table(s.W, s.H)) { small++; continue; }        // nothing to gain, or numbers
                if (only == "world" && !s.Dds) { other++; continue; }  // menus and HUD are the 32-bit ones
                if (only == "cars" && !(s.Dds && own.IsCar(s.Hash))) { other++; continue; }
                if (only == "standard" && !(s.Dds && own.IsStandard(s.Hash))) { other++; continue; }
                l.Add(s);
            }
            return l;
        }

        // Two files for one texture: the game takes a DDS over a PNG, else the first it finds, and the order it finds
        // them in depends on the drive (name order on NTFS, the order they were written on exFAT). So a made-bigger
        // texture never competes with a hand-made one: an HD pack's file for a texture a livery or a theme now covers is
        // deleted, its pack.txt line becomes "<why> <hash>", and making the pack again leaves it out while the other
        // pack is ticked.
        public static void LeaveTo(Dirs d, ICollection<string> hashes, string why)
        {
            if (hashes.Count == 0) return;
            var set = new HashSet<string>(hashes, StringComparer.OrdinalIgnoreCase);
            foreach (var root in new[] { d.Replace, d.Off })
            {
                if (!Directory.Exists(root)) continue;
                foreach (var pack in Directory.GetDirectories(root))
                {
                    string man = Path.Combine(pack, "pack.txt");
                    if (Path.GetFileName(pack) == Liveries.PackName || !File.Exists(man)) continue;
                    var lines = File.ReadAllLines(man).ToList();
                    if (!lines.Any(l => l.StartsWith("settings scale")) || !lines.Any(l => l.Contains("GT5TexPack"))) continue;
                    bool changed = false;
                    for (int i = 0; i < lines.Count; i++)
                    {
                        if (lines[i].StartsWith("again ") && set.Contains(lines[i].Substring(6).Trim())) { lines[i] = why + lines[i].Substring(5); changed = true; continue; }
                        if (!lines[i].StartsWith("done ")) continue;
                        var t = lines[i].Split(new[] { ' ' }, 3);
                        if (t.Length == 3 && set.Contains(t[1])) { DeleteOwn(pack, t[2]); lines[i] = why + " " + t[1]; changed = true; }
                    }
                    if (changed) File.WriteAllLines(man, lines);
                }
            }
        }

        // [hunt] A file named in a pack.txt, in that pack's own folder: only a name of the kind this tool writes
        // ("<hash>_<w>x<h>_<tag>.dds|png", Write). pack.txt is a text file anyone can edit, and a pack can come from
        // someone else: a line naming "..\..\x" or "C:\x" was deleted outside the pack. Anything else: null.
        static readonly Regex OwnOut = new Regex(@"^[0-9A-Fa-f]{16}_[0-9]{1,5}x[0-9]{1,5}_[A-Za-z0-9]{1,16}\.(dds|png)$", RegexOptions.IgnoreCase);
        public static string OwnFile(string pack, string f)
        {
            return f != null && OwnOut.IsMatch(f) ? Path.Combine(pack, f) : null;
        }
        public static void DeleteOwn(string pack, string f)
        {
            string p = OwnFile(pack, f);
            if (p != null) { try { File.Delete(p); } catch { } }
        }

        // The hashes of every file in textures\replace (ticked packs and loose files) but this tool's HD packs and
        // liveries.
        static readonly Regex AnyName = new Regex(@"^([0-9A-Fa-f]{16}).*\.(dds|png)$", RegexOptions.IgnoreCase);
        public static HashSet<string> OtherPackHashes(Dirs d, string self)
        {
            var h = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            if (!Directory.Exists(d.Replace)) return h;
            Action<IEnumerable<string>> add = delegate (IEnumerable<string> files)
            {
                foreach (var f in files) { var m = AnyName.Match(Path.GetFileName(f)); if (m.Success) h.Add(m.Groups[1].Value.ToUpperInvariant()); }
            };
            add(Directory.EnumerateFiles(d.Replace));
            foreach (var pack in Directory.GetDirectories(d.Replace))
            {
                string n = Path.GetFileName(pack);
                if (n.Equals(self, StringComparison.OrdinalIgnoreCase) || n == PackName(2) || n == PackName(4) || n == Liveries.PackName) continue;
                add(Directory.EnumerateFiles(pack, "*", SearchOption.AllDirectories));
            }
            return h;
        }

        // [hunt] Room on the drive for the next textures (their files, and extra bytes of work files) with 1 GB to spare.
        // -1 from FreeBytes (a network path): not told, so yes.
        public const long KeepFree = 1L << 30;
        public static bool Room(string dir, IEnumerable<Src> next, int scale, int max, double extra)
        {
            long free = Files.FreeBytes(dir);
            if (free < 0) return true;
            double need = extra;
            foreach (var s in next) { double disk, vram; Cost(s, Scale(s, scale, max), out disk, out vram); need += disk; }
            return free - need >= KeepFree;
        }

        public static int Scale(Src s, int scale, int max)
        {
            int k = scale;
            while (k > 1 && (s.W * k > max || s.H * k > max)) k /= 2;
            return k;
        }

        // Bytes on disk and in video memory once made: BC1 half a byte a texel, BC3 one, a PNG four in video memory (the
        // port unpacks it) and about two on disk; every level below adds a third.
        public static void Cost(Src s, int k, out double disk, out double vram)
        {
            double t = (double)s.W * k * s.H * k;
            if (s.Bc == 1) { disk = vram = t * 0.5 * 4 / 3; }
            else if (s.Bc == 3) { disk = vram = t * 4 / 3; }
            else { disk = t * 2; vram = t * 4 * 4 / 3; }
        }

        public static int Estimate(Dirs d, Args a)
        {
            var own = Owners.Load(d);
            int rect, small, other;
            var l = Pick(d, a.Get("only", "all"), own, out rect, out small, out other);
            int max = a.Int("max", 4096);
            Console.WriteLine("textures " + l.Count + " rect " + rect + " small " + small + " other " + other);
            Console.WriteLine("dump_bytes " + l.Sum(s => s.Bytes));
            foreach (int sc in new[] { 2, 4 })
            {
                double disk = 0, vram = 0;
                foreach (var s in l) { double dd, vv; Cost(s, Scale(s, sc, max), out dd, out vv); disk += dd; vram += vv; }
                Console.WriteLine("x" + sc + " disk " + (long)disk + " vram " + (long)vram);
            }
            Console.WriteLine("owners " + own.Car.Count + " premium " + own.Premium.Count + " standard_ok " + (own.CanTellStandard ? 1 : 0));
            return 0;
        }

        public sealed class Manifest
        {
            public string Head = "";
            public readonly HashSet<string> Again = new HashSet<string>(StringComparer.OrdinalIgnoreCase);                         // taken out by Mend, to be made again
            public readonly Dictionary<string, string> Done = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);   // hash -> output file
            public readonly HashSet<string> Livery = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            public readonly HashSet<string> Table = new HashSet<string>(StringComparer.OrdinalIgnoreCase);                         // left to the game for good
            public readonly Dictionary<string, string> Mine = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);   // the player changed the picture since: his, no longer the tool's
            public static Manifest Read(string path)
            {
                var m = new Manifest();
                if (!File.Exists(path)) return m;
                foreach (var line in File.ReadAllLines(path))
                {
                    if (line.StartsWith("settings ")) m.Head = line;
                    else if (line.StartsWith("done "))
                    {
                        var t = line.Split(new[] { ' ' }, 3);
                        if (t.Length == 3) { m.Done[t[1]] = t[2]; m.Again.Remove(t[1]); m.Mine.Remove(t[1]); }
                    }
                    else if (line.StartsWith("again ")) m.Again.Add(line.Substring(6).Trim());
                    else if (line.StartsWith("livery ")) m.Livery.Add(line.Substring(7).Trim());
                    else if (line.StartsWith("table ")) m.Table.Add(line.Substring(6).Trim());
                    else if (line.StartsWith("mine ")) { var t = line.Split(new[] { ' ' }, 3); if (t.Length == 3) { m.Mine[t[1]] = t[2]; m.Done.Remove(t[1]); m.Again.Remove(t[1]); } }
                }
                return m;
            }
        }

        public static Dictionary<string, string> Done(string pack) { return Manifest.Read(Path.Combine(pack, "pack.txt")).Done; }
        public static int Make(Dirs d, Args a)
        {
            int scale = a.Int("scale", 2);
            if (scale != 2 && scale != 4) { Console.WriteLine("--scale is 2 or 4"); return 1; }
            string only = a.Get("only", "all").ToLowerInvariant();
            string upscaler = a.Get("upscaler", "builtin").ToLowerInvariant();
            int max = Math.Max(256, Math.Min(8192, a.Int("max", 4096)));
            string name = Files.Clean(a.Get("pack", PackName(scale)));
            if (name == "") name = PackName(scale);
            Say.Add("start", 0, "HD pack x" + scale);
            if (!Directory.Exists(d.Dump) || Src.All(d.Dump).Count == 0)
            {
                Console.WriteLine("No saved textures in " + d.Dump + ". Tick \"Save the game's textures\", play the cars and tracks you want, then make the pack.");
                Say.Add("skip", -1, "No saved textures yet");
                return 2;
            }
            var own = Owners.Load(d);
            if ((only == "standard" && !own.CanTellStandard) || (only == "cars" && own.Car.Count == 0))
            {
                Console.WriteLine("The saved textures don't say which car they belong to yet (" + Path.Combine(d.Dump, "owners.txt") + "). " +
                                  "Save textures again while you look at cars in a dealer or your garage, one car at a time.");
                Say.Add("skip", -1, "Cars not known yet");
                return 2;
            }
            string esrgan = null;
            if (upscaler == "esrgan")
            {
                esrgan = Esrgan.Find(d);
                if (esrgan == null) { Console.WriteLine("Real-ESRGAN is not set up (GT5\\scripts\\add_esrgan.ps1): the built-in upscaler is used."); upscaler = "builtin"; }
            }
            int rect, small, other;
            var list = Pick(d, only, own, out rect, out small, out other);
            Console.WriteLine(list.Count + " textures to make " + scale + "x bigger (" + rect + " read by texel and " + small + " tiny ones stay as they are" +
                              (other > 0 ? ", " + other + " not in \"" + only + "\"" : "") + "), at most " + max + " texels wide, with the " +
                              (upscaler == "esrgan" ? "Real-ESRGAN upscaler for colour (" + esrgan + ")" : "built-in upscaler") + ".");

            // Where the pack is: replace\<name>, or off\<name> when the player unticked it (it is ticked again at the end).
            string dir = Path.Combine(d.Replace, name), offDir = Path.Combine(d.Off, name);
            if (!Directory.Exists(dir) && Directory.Exists(offDir)) dir = offDir;
            Directory.CreateDirectory(dir);
            Files.DeleteTmp(dir);
            string manPath = Path.Combine(dir, "pack.txt");
            var man = Manifest.Read(manPath);
            string head = "settings scale " + scale + " only " + only + " upscaler " + upscaler + " max " + max + " tool " + Tool;
            if (Mend.Before(man.Head) != null && Mend.Renamed(man.Head) == head)      // the same pack by a version before: only what that made wrong is made again
            {
                Mend.Look(d, dir, own, false);
                man = Manifest.Read(manPath);
            }
            if (man.Head != "" && man.Head != head)
            {
                Console.WriteLine("This pack was made with other settings (" + man.Head.Substring(9) + "): it is made again.");
                foreach (var f in man.Done.Values) DeleteOwn(dir, f);
                var his = man.Mine; man = new Manifest();
                foreach (var q in his) man.Mine[q.Key] = q.Value;
            }
            if (man.Head == "")
                File.WriteAllText(manPath, "# Made on this PC by GT5TexPack from the textures this game saved (GT5\\textures\\dump). Never share this folder:\r\n" +
                                           "# it is the game's own pictures, made bigger. GT5TexPack remove --pack \"" + name + "\" takes it out.\r\n" + head + "\r\n" +
                                           string.Concat(man.Mine.Select(q => "mine " + q.Key + " " + q.Value + "\r\n")));
            var livery = Liveries.Hashes(d);
            // A texture another ticked pack already has a picture for is left to that pack (made by hand: better than
            // made bigger), and one made before that another pack has now is taken out of this one.
            var others = OtherPackHashes(d, name);
            int leftToOthers = 0;
            foreach (var kv in man.Done.ToList())
                if (others.Contains(kv.Key)) { DeleteOwn(dir, kv.Value); man.Done.Remove(kv.Key); }
            int done = 0, skipped = 0, failed = 0, fresh = 0, his2 = 0, light = 0;
            bool full = false;
            double bytes = 0;
            var todo = new List<Src>();
            foreach (var s in list)
            {
                string outName;
                if (others.Contains(s.Hash)) { leftToOthers++; continue; }
                if (livery.Contains(s.Hash)) { skipped++; continue; }
                if (man.Table.Contains(s.Hash)) { light++; continue; }
                if (man.Mine.TryGetValue(s.Hash, out outName) && OwnFile(dir, outName) != null && File.Exists(OwnFile(dir, outName))) { his2++; continue; }
                if (man.Done.TryGetValue(s.Hash, out outName) && OwnFile(dir, outName) != null && File.Exists(OwnFile(dir, outName))) { done++; continue; }
                todo.Add(s);
            }
            if (done > 0) Console.WriteLine(done + " made before: carrying on with the other " + todo.Count + ".");
            if (skipped > 0) Console.WriteLine(skipped + " have a livery of yours (GT5\\liveries): left to the livery.");
            if (his2 > 0) Console.WriteLine(his2 + " pictures in it are yours (changed since the pack was made): they stay.");
            if (leftToOthers > 0) Console.WriteLine(leftToOthers + " have a picture in another pack you have ticked: left to that pack.");
            var sw = Stopwatch.StartNew();
            using (var log = new StreamWriter(manPath, true, new UTF8Encoding(false)))
            {
                log.AutoFlush = true;
                int total = done + todo.Count, at = done;
                double lastPct = -1;
                Action<Src, string, double> finished = delegate (Src s, string outName, double len)
                {
                    log.WriteLine(outName == null ? "table " + s.Hash : "done " + s.Hash + " " + outName);
                    if (outName == null) light++; else fresh++;
                    bytes += len; at++;
                    double pct = 100.0 * at / Math.Max(1, total);
                    if ((int)pct != (int)lastPct) { lastPct = pct; Say.Add("make", pct * 0.99, "Making the pack: " + at + " of " + total); }
                };
                Func<IEnumerable<Src>, double, bool> room = delegate (IEnumerable<Src> next, double extra) { return Room(dir, next, scale, max, extra); };
                if (upscaler == "esrgan")
                    Esrgan.MakeAll(d, esrgan, todo, scale, max, dir, own, finished, ref failed, room, ref full);
                else
                    foreach (var s in todo)
                    {
                        if (!room(new[] { s }, 0)) { full = true; break; }
                        try
                        {
                            double len; string outName = MakeOne(s, scale, max, dir, own.IsCar(s.Hash), null, out len);
                            finished(s, outName, len);
                            // A big one leaves a few hundred MB of buffers: given back before the next, not later.
                            if ((long)s.W * s.H * scale * scale >= 2048L * 2048) GC.Collect();
                        }
                        catch (Exception e)
                        {
                            if (!room(new Src[0], 0)) { full = true; break; }   // it failed as the drive filled up
                            failed++;
                            Console.WriteLine(s.Name + ": left as it is (" + e.Message + ")");
                        }
                    }
            }
            if (full)
            {
                // [hunt] The drive filled up: every texture after this failed one by one, and the pack still said "done".
                Files.DeleteTmp(dir);
                // (the launcher reads "not enough space" as its own sentence about disk space: fail.space)
                Console.WriteLine("There's not enough space on the drive the game is on (less than " + Say.MB(KeepFree) + " free): the pack stopped after " + (done + fresh) +
                                  " of " + (done + todo.Count) + " textures. Free some space (or make it with a smaller size) and make it again: it carries on from there.");
                Say.Add("fail", -1, "The drive is full: stopped at " + (done + fresh) + " of " + (done + todo.Count));
                return 1;
            }
            // One HD pack is used at a time: the other size's goes to textures\off (kept).
            foreach (int other2 in new[] { 2, 4 })
            {
                if (other2 == scale) continue;
                string o2 = Path.Combine(d.Replace, PackName(other2));
                if (Directory.Exists(o2) && File.Exists(Path.Combine(o2, "pack.txt")) && !Directory.Exists(Path.Combine(d.Off, PackName(other2))))
                {
                    try { Directory.CreateDirectory(d.Off); Directory.Move(o2, Path.Combine(d.Off, PackName(other2))); Console.WriteLine("\"" + PackName(other2) + "\" is unticked (moved to textures\\off): one HD pack at a time."); }
                    catch (Exception e) { Console.WriteLine("\"" + PackName(other2) + "\" couldn't be unticked: " + e.Message); }
                }
            }
            if (dir == offDir)
            {
                try { Directory.CreateDirectory(d.Replace); Directory.Move(offDir, Path.Combine(d.Replace, name)); dir = Path.Combine(d.Replace, name); }
                catch (Exception e) { Console.WriteLine("The pack is in textures\\off and couldn't be ticked: " + e.Message); }
            }
            long size = Files.DirBytes(dir);
            if (light > 0) Console.WriteLine(light + " say where the sun falls on a track: the game uses its own.");
            Console.WriteLine("Made " + fresh + " textures in " + sw.Elapsed.TotalSeconds.ToString("0") + " s" + (failed > 0 ? " (" + failed + " left as they are, see above)" : "") +
                              ". The pack \"" + name + "\" holds " + (done + fresh) + " textures, " + Say.MB(size) + " on disk, in " + dir + ". The game uses it from its next start.");
            Say.Add("done", 100, "Made " + (done + fresh) + " textures, " + Say.MB(size));
            return 0;
        }

        // One texture made bigger with the built-in upscaler (or with colour from Real-ESRGAN: esrganRgb, already the
        // right size), its mip levels made and written in its own format. Returns the file name; null for a light table, which isn't made.
        public static string MakeOne(Src s, int scale, int max, string dir, bool car, byte[] esrganRgb, out double len)
        {
            int w, h, fmt;
            byte[] px = Pic.Load(s.Path, out w, out h, out fmt);
            int k = Scale(s, scale, max);
            if (w != s.W || h != s.H) throw new InvalidDataException("its size is not the one its name says");
            if (k < 2) throw new InvalidDataException("already " + w + "x" + h);
            if (Kind.Table(w, h)) throw new InvalidDataException("a table of numbers, not a picture");
            len = 0;
            if (s.Dds && Kind.Light(px, w, h)) return null;
            bool normal = Kind.Normal(px, w, h);
            int alpha = Kind.Alpha(px, w, h, car);
            bool wx = Kind.Tiles(px, w, h, true), wy = Kind.Tiles(px, w, h, false);
            byte[] up = Up.Builtin(px, w, h, k, wx, wy, normal, alpha, s.Dds, !Kind.Data(px, w, h));
            int W = w * k, H = h * k;
            if (esrganRgb != null && !normal && !Kind.Data(px, w, h))
                for (int i = 0; i < W * H; i++) { up[i * 4] = esrganRgb[i * 4]; up[i * 4 + 1] = esrganRgb[i * 4 + 1]; up[i * 4 + 2] = esrganRgb[i * 4 + 2]; }
            // (where a texel of a car is clear and black the game's picture is black: so is this one, whoever gave the colour, and of 32 bits too)
            if (alpha == 2 && (s.Dds ? esrganRgb != null : car))
                for (int i = 0; i < W * H; i++) if (Mend.Empty(px, i / W / k * w + i % W / k)) up[i * 4] = up[i * 4 + 1] = up[i * 4 + 2] = 0;
            return Write(s.Hash, s.Bc, up, W, H, Kind.Cut(px, w, h, s.Bc, car), dir, "hd", out len);
        }

        // An RGBA8 picture to <hash>_<W>x<H>_<tag>.dds|png in dir: BC1 / BC3 with every mip level, or a PNG for a
        // 32-bit texture (the port makes its mip levels).
        public static string Write(string hash, int bc, byte[] rgba, int W, int H, bool cutout, string dir, string tag, out double len)
        {
            string outName = hash + "_" + W + "x" + H + "_" + tag + (bc == 0 ? ".png" : ".dds");
            string path = Path.Combine(dir, outName);
            if (bc == 0) Pic.SavePng(path, rgba, W, H);
            else
            {
                List<int[]> sizes;
                var enc = new List<byte[]>();
                int f = bc == 1 ? Pic.BC1 : Pic.BC3;
                var levels = Mips.ForDds(rgba, W, H, f, cutout, out sizes);
                for (int i = 0; i < levels.Count; i++) enc.Add(Bc.Encode(levels[i], sizes[i][0], sizes[i][1], f));
                Pic.SaveDds(path, enc, W, H, f);
            }
            len = new FileInfo(path).Length;
            return outName;
        }

        public static int Remove(Dirs d, Args a)
        {
            var names = new List<string>();
            if (a.Has("hd")) { names.Add(PackName(2)); names.Add(PackName(4)); }
            else names.Add(Files.Clean(a.Get("pack", "")));
            if (names[0] == "") { Console.WriteLine("--pack <name> or --hd"); return 1; }
            Say.Add("start", 0, "Removing " + string.Join(", ", names.ToArray()));
            int n = 0;
            foreach (var name in names)
            foreach (var root in new[] { d.Replace, d.Off })
            {
                string dir = Path.Combine(root, name);
                if (!Directory.Exists(dir)) continue;
                if (!File.Exists(Path.Combine(dir, "pack.txt")) || !File.ReadAllText(Path.Combine(dir, "pack.txt")).Contains("GT5TexPack"))
                {
                    Console.WriteLine(dir + " was not made by this tool: left as it is (remove it yourself if you want).");
                    continue;
                }
                Directory.Delete(dir, true);
                Console.WriteLine("Removed " + dir);
                n++;
            }
            if (n == 0) { Say.Add("skip", -1, "No such pack"); return 2; }
            Say.Add("done", 100, "Removed");
            return 0;
        }
    }

    // ---- packs a version before 4 made -------------------------------------------------------------------------------------
    // "GT5TexPack 1" (the port up to v1.5.0) and "GT5TexPack 2" (v1.6.0) lost the colour of a 32-bit texture wherever its alpha was 0, made tables of numbers
    // bigger, and took the alpha of many cars for a cut-out: cars came out black, or without what mirrors in them. All up to "GT5TexPack 3" (v1.6.1) made the
    // tracks' light tables bigger, and the smaller levels of cut-outs too thin: patches of shade on the road, rails and signs gone a few metres away. Mend looks
    // through a pack once and takes out what is wrong (the game shows its own texture there), then makes only those again. It can be
    // ended at any moment and carries on the next time: pack.txt says "tool GT5TexPack 4" once it is looked through, "again <hash>"
    // for what is still to be made, "table <hash>" for what never will and "mine <hash> <file>" for a picture the player changed. Only
    // files this tool made are touched, never a player's own pictures.
    static class Mend
    {
        public static readonly string[] Old = { "GT5TexPack 1", "GT5TexPack 2", "GT5TexPack 3" };      // (1 and 2 made the same things wrong, 2 only draws finer; a pack 3 made, or put right, has only the light tables and the levels wrong)
        static readonly Regex OldHead = new Regex("^settings (?:scale [1-9][0-9]* .*|liveries) tool (GT5TexPack [123])$");
        // The version before 4 that wrote this head of a pack.txt; null for any other, a name nobody knows, or none: such a pack is left alone.
        public static string Before(string head) { var m = OldHead.Match(head); return m.Success ? m.Groups[1].Value : null; }
        public static string Renamed(string head) { return head.Substring(0, head.Length - Before(head).Length) + PackMaker.Tool; }
        const string Bent = "a plain colour, taken for a normal map";      // (made by the built-in upscaler in every pack)
        [DllImport("ntdll.dll")] static extern int NtSetInformationProcess(IntPtr process, int what, ref int value, int size);
        [DllImport("kernel32.dll")] static extern bool SetPriorityClass(IntPtr process, uint what);
        [DllImport("kernel32.dll")] static extern IntPtr GetCurrentProcess();

        // The packs in use only: one that is unticked is looked through once it is ticked again.
        public static int Run(Dirs d, Args a)
        {
            Behind();
            if (!Directory.Exists(d.Replace)) { Console.WriteLine("No packs."); return 2; }
            FileStream one;
            try { one = new FileStream(Path.Combine(d.Tex, "mend.lock"), FileMode.OpenOrCreate, FileAccess.Write, FileShare.None, 8, FileOptions.DeleteOnClose); }
            catch (IOException) { Console.WriteLine("It is being done already."); return 2; }
            using (one)
            {
                bool wait = !a.Has("now");
                var own = Owners.Load(d);
                var todo = new List<string>();
                int packs = 0, code = 0;
                // The tables of every pack first, whether the game runs or not: that's quick, and they turned cars black.
                var dump = Dump(d);
                foreach (var pack in Directory.GetDirectories(d.Replace)) if (File.Exists(Path.Combine(pack, "pack.txt"))) Tables(pack, dump);
                foreach (var pack in Directory.GetDirectories(d.Replace))
                {
                    string man = Path.Combine(pack, "pack.txt");
                    if (!File.Exists(man)) continue;
                    var m = PackMaker.Manifest.Read(man);
                    if (Before(m.Head) != null)
                    {
                        packs++;
                        if (m.Head.StartsWith("settings liveries ")) Worn(d, pack, own, wait); else { Look(d, pack, own, wait); todo.Add(pack); }
                    }
                    else if (m.Again.Count > 0 && m.Head.StartsWith("settings scale ") && m.Head.EndsWith(" tool " + PackMaker.Tool)) { packs++; todo.Add(pack); }
                }
                foreach (var pack in todo) code = Math.Max(code, Again(d, pack, own, wait));      // (first everything wrong is out)
                if (packs == 0) Console.WriteLine("Nothing to put right.");
                return packs == 0 ? 2 : code;
            }
        }

        // Behind everything else on the PC: idle time, the slow lane to the drive, half of the processors. (Not Windows' background mode:
        // that leaves a program 32 MB of memory at hand, and this one needs hundreds.)
        static void Behind()
        {
            try
            {
                SetPriorityClass(GetCurrentProcess(), 0x40);            // IDLE_PRIORITY_CLASS
                int low = 1; NtSetInformationProcess(GetCurrentProcess(), 33, ref low, 4);      // ProcessIoPriority: low
                var me = Process.GetCurrentProcess();
                long all = me.ProcessorAffinity.ToInt64(), some = 0;
                int n = 0, take = Math.Max(1, Environment.ProcessorCount / 2);
                for (int i = 63; i >= 0 && n < take; i--) if ((all >> i & 1) != 0) { some |= 1L << i; n++; }
                if (some != 0) me.ProcessorAffinity = new IntPtr(some);
            }
            catch { }
        }
        // While the game runs it needs the memory and the drive more: nothing is looked through or made then.
        static readonly Stopwatch asked = new Stopwatch();
        static void Wait(Dirs d, bool wait)
        {
            while (wait)
            {
                if (asked.IsRunning && asked.ElapsedMilliseconds < 1000) return;      // (not running a moment ago)
                bool up = false;
                foreach (var p in Process.GetProcessesByName("gt5"))
                    using (p) { try { if (p.MainModule.FileName.StartsWith(d.Gt5, StringComparison.OrdinalIgnoreCase)) up = true; } catch { up = true; } }
                if (!up) { asked.Restart(); return; }
                asked.Reset(); Thread.Sleep(3000);
            }
        }
        // Again for up to 3 s: the launcher may be reading the file.
        static void Patient(Action a) { for (int i = 0; ; i++) try { a(); return; } catch (Exception) { if (i == 30) throw; Thread.Sleep(100); } }
        static void Free(string file) { try { if ((File.GetAttributes(file) & FileAttributes.ReadOnly) != 0) File.SetAttributes(file, FileAttributes.Normal); } catch (Exception) { } }
        // pack.txt written whole, or a line more. Its time stays: the launcher counts the textures saved since then, and what is younger is the player's.
        static void Put(string man, List<string> lines, DateTime when)
        {
            string tmp = man + ".new"; Free(man); Free(tmp);
            Patient(delegate { File.WriteAllLines(tmp, lines.ToArray(), new UTF8Encoding(false)); try { File.Replace(tmp, man, null); } catch (Exception) { Files.Replace(tmp, man); } });
            Date(man, when);
        }
        static void Note(string man, string line, DateTime when) { Patient(delegate { File.AppendAllText(man, line + "\r\n", new UTF8Encoding(false)); }); Date(man, when); }
        static void Date(string file, DateTime when) { try { File.SetLastWriteTimeUtc(file, when); } catch (Exception) { } }
        // The tool writes a picture's line after the picture. One younger than pack.txt was changed since: it is the player's own work.
        static bool Theirs(string file, DateTime when) { return File.Exists(file) && File.GetLastWriteTimeUtc(file) > when.AddSeconds(5); }

        // What the version before made wrong of a texture; null: nothing.
        public static string Wrong(byte[] px, int w, int h, int bc, bool car)
        {
            if (Kind.Table(w, h)) return "a table";
            if (Kind.Normal(px, w, h, false) && !Kind.Normal(px, w, h)) return Bent;
            if (bc == 1) return null;                                                       // (its alpha is there or not)
            // A menu's picture (the menus' are of any size, the others 2, 4, 8 ...) only when it got a dark line round it.
            bool menu = !car && ((w & (w - 1)) != 0 || (h & (h - 1)) != 0);
            if (bc == 0)
                for (int i = 0; i < px.Length; i += 4)
                {
                    int a = px[i + 3];
                    if (a == 255 || menu && a > 0) continue;
                    for (int k = 0; k < 3; k++)
                    {
                        int v = px[i + k], was = a == 0 ? 0 : (((v * a + 127) / 255) * 255 + a / 2) / a;
                        if (Math.Abs(v - was) > (a == 0 ? 15 : 8)) return "its colour";
                    }
                }
            if (menu) return null;
            int before = Kind.AlphaOf2(px, w, h), now = Kind.Alpha(px, w, h, car);
            if (before != now) return "its alpha";
            if (now != 1) return null;
            // A cut-out for both. But black that is clear took on its neighbour's colour 16 texels far, and a black surface of a car shows
            // that. (Fences and trees are made again with them: the list of the cars' textures doesn't have those of a race with many cars.)
            for (int y = 3; y < h - 3; y++)
                for (int x = 3; x < w - 3; x++)
                {
                    bool deep = Empty(px, y * w + x);
                    for (int k = 1; k <= 3 && deep; k++) deep = Empty(px, y * w + x - k) && Empty(px, y * w + x + k) && Empty(px, (y - k) * w + x) && Empty(px, (y + k) * w + x);
                    if (deep) return "its black";
                }
            return null;
        }
        // Deletes a file of the pack. It may be read-only (copied from a disc or a backup), or the game is reading it, which takes a moment:
        // 3 s of waiting in all, not for each of them.
        static int patience = 30;
        static bool Gone(string file)
        {
            for (bool freed = false; ; )
            {
                try { File.Delete(file); return true; }
                catch (Exception)
                {
                    if (!freed) { freed = true; Free(file); continue; }
                    if (patience <= 0) return false;
                    patience--; Thread.Sleep(100);
                }
            }
        }
        // The smaller levels of a cut-out, made again from the picture's own top level: that stays byte for byte, with the colour Real-ESRGAN gave it, and the
        // saved texture needn't be there: only a cut-out's levels were ever anything but plain averages, so the file itself says it. Written over those in the file: ended in the middle, they are found wrong again the next time. True: they were wrong.
        static bool Levels(string file, DateTime when)
        {
            var b = File.ReadAllBytes(file); int w, h, f, at = 128, first = 0; List<int[]> size;
            var top = Pic.LoadDds(b, out w, out h, out f);
            if (f != Pic.BC1 && f != Pic.BC3 || Kind.Alpha(top, w, h, true) == 0) return false;
            var l = Mips.ForDds(top, w, h, f, true, out size);
            if (b.Length != 128 + size.Sum(z => (z[0] + 3L) / 4 * ((z[1] + 3) / 4) * (f == Pic.BC1 ? 8 : 16))) return false;                 // (not as this tool writes them)
            bool wrong = false;
            for (int i = 0; i < l.Count && !wrong; i++)
            {
                int n = (size[i][0] + 3) / 4 * ((size[i][1] + 3) / 4) * (f == Pic.BC1 ? 8 : 16);
                if (i == 0) first = at + n;
                else
                {
                    var was = Bc.Decode(b, at, size[i][0], size[i][1], f); Func<byte[], bool> other = delegate (byte[] q) { long off = 0; for (int k = 3; k < q.Length; k += 4) off += Math.Abs(was[k] - q[k]); return off > q.Length; };
                    wrong = other(l[i]) && other(Bc.Decode(Bc.Encode(l[i], size[i][0], size[i][1], f), 0, size[i][0], size[i][1], f));                 // (by more than packing it takes away)
                }
                at += n;
            }
            if (!wrong) return false;
            var now = Enumerable.Range(1, l.Count - 1).Select(i => Bc.Encode(l[i], size[i][0], size[i][1], f)).ToList();
            Free(file);
            Patient(delegate { using (var o = new FileStream(file, FileMode.Open, FileAccess.Write, FileShare.None)) { o.Position = first; foreach (var e in now) o.Write(e, 0, e.Length); } });
            Date(file, when);
            return true;
        }
        public static bool Empty(byte[] p, int i) { return p[i * 4 + 3] == 0 && p[i * 4] == 0 && p[i * 4 + 1] == 0 && p[i * 4 + 2] == 0; }

        // Takes the tables out of a pack, by their size alone. The saved original says it where it is still there (a strip that would have
        // become too long was made less big than the rest of the pack), else the name does.
        static readonly Regex Size = new Regex("^[0-9A-Fa-f]{16}_([0-9]+)x([0-9]+)_");
        static void Tables(string pack, Dictionary<string, Src> dump)
        {
            string man = Path.Combine(pack, "pack.txt");
            DateTime when = File.GetLastWriteTimeUtc(man);
            var lines = File.ReadAllLines(man).ToList();
            int head = lines.FindLastIndex(l => l.StartsWith("settings ")), scale, tables = 0, his = 0;
            if (head < 0 || Before(lines[head]) == null || !int.TryParse(lines[head].Split(' ')[2], out scale)) return;      // (the liveries' has no scale)
            for (int i = 0; i < lines.Count; i++)
            {
                string[] t = lines[i].Split(new[] { ' ' }, 3);
                string file = t[0] == "done" && t.Length == 3 ? PackMaker.OwnFile(pack, t[2]) : null;
                if (file == null) continue;
                Src s; var m = Size.Match(t[2]);
                int w = int.Parse(m.Groups[1].Value) / scale, h = int.Parse(m.Groups[2].Value) / scale;
                if (dump.TryGetValue(t[1], out s)) { w = s.W; h = s.H; }
                if (!Kind.Table(w, h)) continue;
                if (Theirs(file, when)) { lines[i] = "mine " + t[1] + " " + t[2]; his++; }
                else { lines[i] = (Gone(file) ? "table " : "again ") + t[1]; tables++; }
            }
            if (tables + his > 0) Put(man, lines, when);
            if (tables > 0) Console.WriteLine("\"" + Path.GetFileName(pack) + "\": " + tables + " tables of numbers are out of it: the game uses its own.");
        }
        // Takes out what else is wrong in it, and writes down what has to be made again. What was found right stands in "pack.txt.seen4":
        // ended in the middle, the next look goes on from there.
        public static void Look(Dirs d, string pack, Owners own, bool wait)
        {
            var dump = Dump(d);
            Tables(pack, dump);
            string man = Path.Combine(pack, "pack.txt"), seen = man + ".seen4";
            DateTime when = File.GetLastWriteTimeUtc(man);
            var lines = File.ReadAllLines(man).ToList();
            int head = lines.FindLastIndex(l => l.StartsWith("settings ")), wrong = 0, blind = 0, his = 0, light = 0, levels = 0;
            if (head < 0 || Before(lines[head]) == null) return;
            bool before3 = Before(lines[head]) != "GT5TexPack 3"; Gone(man + ".seen");      // (what v1.6.1 found right was looked at for less)
            int scale; int.TryParse(lines[head].Split(' ')[2], out scale);
            bool esrgan = lines[head].Contains(" upscaler esrgan ");
            Console.WriteLine("\"" + Path.GetFileName(pack) + "\" was made by " + Before(lines[head]) + ": it is looked through.");
            var right = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            StreamWriter note = null;
            try { if (File.Exists(seen)) { Free(seen); right.UnionWith(File.ReadAllLines(seen)); } note = new StreamWriter(seen, true, new UTF8Encoding(false)) { AutoFlush = true }; } catch (Exception) { }
            // The cars' first.
            var rest = Enumerable.Range(0, lines.Count).Where(i => { var t = lines[i].Split(new[] { ' ' }, 3); return t[0] == "done" && t.Length == 3 && PackMaker.OwnFile(pack, t[2]) != null; })
                                 .OrderBy(i => own.IsCar(lines[i].Substring(5, 16)) ? 0 : 1).ToList();
            using (note)
                foreach (int i in rest)
                {
                    string[] t = lines[i].Split(new[] { ' ' }, 3);
                    string hash = t[1], file = PackMaker.OwnFile(pack, t[2]);
                    try
                    {
                        if (Theirs(file, when)) { lines[i] = "mine " + hash + " " + t[2]; his++; continue; }
                        if (File.Exists(file))
                        {
                            Src s; int w, h, f;
                            if (right.Contains(hash)) continue;
                            bool dds = file.EndsWith(".dds", StringComparison.OrdinalIgnoreCase);
                            if (!dump.TryGetValue(hash, out s))
                            {
                                blind++; Wait(d, wait);
                                if (!dds) continue;
                                // The pack's own picture has to do. (A light table made bigger lost some of its white corner: made as small as it was, it still has 160 of it.)
                                var q = Pic.Load(file, out w, out h, out f); List<int[]> z; var small = Mips.Chain(q, w, h, false, out z); int m = 0;
                                while (2 << m <= scale && m + 1 < z.Count) m++;
                                if (Kind.Light(small[m], z[m][0], z[m][1], 160)) { if (Gone(file)) { lines[i] = "table " + hash; light++; } }
                                else if (!own.IsCar(hash) && Levels(file, when)) levels++;
                                continue;
                            }
                            Wait(d, wait);
                            var px = Pic.Load(s.Path, out w, out h, out f);
                            if (s.Dds && Kind.Light(px, w, h)) { lines[i] = (Gone(file) ? "table " : "again ") + hash; light++; continue; }
                            string why = before3 ? Wrong(px, w, h, s.Bc, own.IsCar(hash)) : null;
                            if (why == null && dds && Kind.Cut(px, w, h, s.Bc, own.IsCar(hash))) try { if (Levels(file, when)) levels++; } catch (IOException) { why = "its levels"; } catch (UnauthorizedAccessException) { why = "its levels"; }
                            if (why == null) { try { if (note != null) note.WriteLine(hash); } catch (IOException) { } continue; }
                            // (what Real-ESRGAN made of the colour is right and is kept for the new one: "<name>.was", which the game doesn't read)
                            if (esrgan && s.Bc == 3 && why != Bent) { try { Gone(file + ".was"); File.Move(file, file + ".was"); } catch (Exception) { } }
                            Gone(file);
                        }
                        lines[i] = "again " + hash;
                        wrong++;
                    }
                    catch (Exception e) { Console.WriteLine(t[2] + ": left as it is (" + e.Message + ")"); }
                }
            lines[head] = Renamed(lines[head]);
            Put(man, lines, when);
            Gone(seen);
            Console.WriteLine(wrong + " of the other " + rest.Count + " were wrong and are made again; until then the game shows its own." +
                              (light > 0 ? " " + light + " say where the sun falls on a track and are out of it: the game uses its own." : "") +
                              (levels > 0 ? " " + levels + " got new smaller sizes: rails, signs and fences stay to be seen from far away." : "") +
                              (his > 0 ? " " + his + " are the player's own work (changed since the pack was made): they stay." : "") +
                              (blind > 0 ? " " + blind + " could only be looked at as they are now: their saved textures are gone." : ""));
        }
        static Dictionary<string, Src> Dump(Dirs d)
        {
            var o = new Dictionary<string, Src>(StringComparer.OrdinalIgnoreCase);
            foreach (var s in Src.All(d.Dump)) o[s.Hash] = s;
            return o;
        }

        // Makes them again, with the pack's own settings.
        static int Again(Dirs d, string pack, Owners own, bool wait)
        {
            string man = Path.Combine(pack, "pack.txt");
            DateTime when = File.GetLastWriteTimeUtc(man);
            var m = PackMaker.Manifest.Read(man);
            var set = m.Head.Split(' ');
            int scale = 2, max = 4096, made = 0, n = 0;
            for (int i = 0; i + 1 < set.Length; i++) { if (set[i] == "scale") int.TryParse(set[i + 1], out scale); if (set[i] == "max") int.TryParse(set[i + 1], out max); }
            var livery = Liveries.Hashes(d);
            var others = PackMaker.OtherPackHashes(d, Path.GetFileName(pack));
            var dump = Dump(d);
            var not = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);     // what isn't made, and the word for it
            bool full = false;
            Files.DeleteTmp(pack);
            Free(man);
            foreach (var hash in m.Again.OrderBy(q => own.IsCar(q) ? 0 : 1).ToList())
            {
                Src s;
                if (++n % 50 == 0) Say.Add("make", 100.0 * n / m.Again.Count, "Made again: " + n + " of " + m.Again.Count);
                if (livery.Contains(hash)) { not[hash] = "livery"; continue; }
                if (others.Contains(hash)) { not[hash] = "other"; continue; }
                if (!dump.TryGetValue(hash, out s)) { not[hash] = "left"; continue; }
                Wait(d, wait);
                int k = PackMaker.Scale(s, scale, max), w = 0, h = 0, f;
                string name = Path.Combine(pack, hash + "_" + s.W * k + "x" + s.H * k + "_hd");
                if (!Gone(name + ".png") || !Gone(name + ".dds")) continue;                     // another program holds the wrong one: the next time
                if (Kind.Table(s.W, s.H)) { not[hash] = "table"; continue; }
                if (!PackMaker.Room(pack, new[] { s }, scale, max, 0)) { full = true; break; }
                try
                {
                    string was = name + ".dds.was";
                    byte[] rgb = null;
                    if (File.Exists(was)) { try { rgb = Pic.LoadDds(File.ReadAllBytes(was), out w, out h, out f); } catch (Exception) { } if (w != s.W * k || h != s.H * k) rgb = null; }
                    double len;
                    string made1 = PackMaker.MakeOne(s, scale, max, pack, own.IsCar(hash), rgb, out len);
                    if (made1 == null) { not[hash] = "table"; continue; }
                    Date(Path.Combine(pack, made1), when);                                      // (not younger than pack.txt: it is the tool's)
                    Note(man, "done " + hash + " " + made1, when);
                    made++;
                    Gone(was);
                    if ((long)s.W * s.H * k * k >= 2048L * 2048) GC.Collect();
                }
                catch (Exception e)
                {
                    if (!PackMaker.Room(pack, new Src[0], scale, max, 0)) { full = true; break; }      // it failed as the drive filled up
                    if (!not.ContainsKey(hash)) not[hash] = "left";
                    Console.WriteLine(s.Name + ": left as it is (" + e.Message + ")");
                }
            }
            // An "again" that was dealt with goes; the rest waits for room on the drive.
            var now = PackMaker.Manifest.Read(man);
            var lines = new List<string>();
            foreach (var l in File.ReadAllLines(man))
            {
                string word, hash = l.StartsWith("again ") ? l.Substring(6).Trim() : null;
                if (hash == null || now.Again.Contains(hash) && !not.ContainsKey(hash)) lines.Add(l);
                else if (!now.Done.ContainsKey(hash) && not.TryGetValue(hash, out word)) lines.Add(word + " " + hash);
            }
            Put(man, lines, when);
            // Kept for a new one that isn't made after all (a livery, another pack).
            var open = new HashSet<string>(lines.Where(l => l.StartsWith("again ")).Select(l => l.Substring(6).Trim()), StringComparer.OrdinalIgnoreCase);
            foreach (var x in Directory.GetFiles(pack, "*_hd.dds.was")) { string q = Path.GetFileName(x); if (PackMaker.OwnFile(pack, q.Substring(0, q.Length - 4)) != null && !open.Contains(q.Substring(0, 16))) Gone(x); }
            Console.WriteLine("MENDED \"" + Path.GetFileName(pack) + "\": " + made + " textures made again" + (not.Count > 0 ? ", " + not.Count + " left to the game" : "") +
                              (full ? ". There's not enough space on the drive for the rest: it waits" : "") + ".");
            return full ? 1 : 0;
        }

        // The liveries' pack: the player's pictures are laid over the game's texture again where that was made wrong. A livery whose
        // picture or saved texture isn't there any more stays as it is.
        static void Worn(Dirs d, string pack, Owners own, bool wait)
        {
            string man = Path.Combine(pack, "pack.txt");
            DateTime when = File.GetLastWriteTimeUtc(man);
            var lines = File.ReadAllLines(man).ToList();
            var dump = Dump(d);
            int made = 0; bool before3 = !lines.Any(l => Before(l) == "GT5TexPack 3");
            for (int i = 0; i < lines.Count; i++)
            {
                var m = Regex.Match(lines[i], "^done ([0-9A-Fa-f]{16}) (.+?) from (.+)$");
                Src s; int w, h, f, ow, oh;
                if (!m.Success || PackMaker.OwnFile(pack, m.Groups[2].Value) == null || !dump.TryGetValue(m.Groups[1].Value, out s)) continue;
                try
                {
                    if (Theirs(PackMaker.OwnFile(pack, m.Groups[2].Value), when)) continue;      // (or made again already, and then ended)
                    Wait(d, wait);
                    var px = Pic.Load(s.Path, out w, out h, out f);
                    bool car = own.IsCar(s.Hash);
                    if (!before3 || !Kind.Table(w, h) && Wrong(px, w, h, s.Bc, car) == null)
                    {
                        string file = PackMaker.OwnFile(pack, m.Groups[2].Value);
                        if (file.EndsWith(".dds", StringComparison.OrdinalIgnoreCase) && Kind.Cut(px, w, h, s.Bc, car) && Levels(file, when)) made++;
                        continue;
                    }
                    string mine = Liveries.PictureOf(Path.Combine(d.Liveries, Files.Clean(m.Groups[3].Value)), s.Hash);
                    if (mine == null) continue;
                    var over = Pic.LoadPng(mine, out ow, out oh, Liveries.StoreMax);
                    if (Liveries.SizeProblem(w, h, ow, oh) != null || s.Rect && ow != w) continue;
                    double len; Free(PackMaker.OwnFile(pack, m.Groups[2].Value));
                    Liveries.Lay(s, px, w, h, over, ow, oh, car, pack, out len);
                    made++;
                }
                catch (Exception e) { Console.WriteLine(m.Groups[2].Value + ": left as it is (" + e.Message + ")"); }
            }
            for (int i = 0; i < lines.Count; i++) if (Before(lines[i]) != null) lines[i] = Renamed(lines[i]);
            Put(man, lines, DateTime.UtcNow);
            Console.WriteLine("MENDED \"" + Path.GetFileName(pack) + "\": " + made + " textures made again.");
        }
    }

    // ---- Real-ESRGAN (ncnn Vulkan), when the player has it: colour only, in batches ----------------------------------------
    static class Esrgan
    {
        public const string ExeName = "realesrgan-ncnn-vulkan.exe";
        // GT5\deps\esrgan\realesrgan-ncnn-vulkan.exe (fetched), or the folder in GT5\deps\esrgan\path.txt (the player's copy).
        public static string Find(Dirs d)
        {
            string dir = Path.Combine(d.Deps, "esrgan");
            string exe = Path.Combine(dir, ExeName);
            if (!File.Exists(exe))
            {
                string p = Path.Combine(dir, "path.txt");
                if (!File.Exists(p)) return null;
                exe = Path.Combine(File.ReadAllText(p).Trim(), ExeName);
            }
            if (!File.Exists(exe)) return null;
            string models = Path.Combine(Path.GetDirectoryName(exe), "models");
            if (!File.Exists(Path.Combine(models, "realesrgan-x4plus.param")) || !File.Exists(Path.Combine(models, "realesrgan-x4plus.bin"))) return null;
            return exe;
        }

        const int Pad = 8;   // source texels around each picture (wrapped or held), cut off again afterwards

        // The mean colour of each square of a picture: what is four times as large must have the same ones. On some graphics cards single
        // pictures come back black or in wrong colours, with exit code 0.
        public static int[] Means(byte[] p, int w, int h, int cell)
        {
            int bw = (w + cell - 1) / cell, bh = (h + cell - 1) / cell;
            var sum = new long[bw * bh * 3]; var n = new int[bw * bh]; var m = new int[bw * bh * 3];
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                {
                    int b = y / cell * bw + x / cell, q = (y * w + x) * 4;
                    sum[b * 3] += p[q]; sum[b * 3 + 1] += p[q + 1]; sum[b * 3 + 2] += p[q + 2]; n[b]++;
                }
            for (int i = 0; i < m.Length; i++) m[i] = (int)(sum[i] / n[i / 3]);
            return m;
        }
        public static bool Broken(int[] was, int[] now)
        {
            if (was.Length != now.Length) return true;
            int far = 0; long a = 0, b = 0;
            for (int i = 0; i < was.Length; i++) { a += was[i]; b += now[i]; if (Math.Abs(was[i] - now[i]) > 48) far++; }
            return far * 20 > was.Length || a > 8L * was.Length && b * 2 < a;
        }

        public static void MakeAll(Dirs d, string exe, List<Src> todo, int scale, int max, string dir, Owners own, Action<Src, string, double> finished, ref int failed,
                                   Func<IEnumerable<Src>, double, bool> room, ref bool full)
        {
            string work = Path.Combine(d.Tex, "esrgan_work"); int wrong = 0;
            for (int b0 = 0; b0 < todo.Count && !full; b0 += 24)
            {
                var batch = new List<Src>();
                for (int i = b0; i < Math.Min(todo.Count, b0 + 24); i++) batch.Add(todo[i]);
                if (Directory.Exists(work)) Directory.Delete(work, true);
                // [hunt] the batch's files and its work pictures (in at 1x, out at 4x as PNGs: about 40 bytes a texel)
                if (!room(batch, batch.Sum(s => 40.0 * s.W * s.H))) { full = true; break; }
                string inDir = Path.Combine(work, "in"), outDir = Path.Combine(work, "out");
                Directory.CreateDirectory(inDir); Directory.CreateDirectory(outDir);
                var meta = new Dictionary<string, int[]>(); var means = new Dictionary<string, int[]>();
                foreach (var s in batch)
                {
                    try
                    {
                        int w, h, fmt;
                        byte[] px = Pic.Load(s.Path, out w, out h, out fmt);
                        if (Kind.Normal(px, w, h) || Kind.Data(px, w, h) || s.Dds && Kind.Light(px, w, h) || PackMaker.Scale(s, scale, max) < 2) continue;   // built in for these
                        bool wx = Kind.Tiles(px, w, h, true), wy = Kind.Tiles(px, w, h, false);
                        int pw = w + 2 * Pad, ph = h + 2 * Pad;
                        var p = new byte[pw * ph * 4];
                        for (int y = 0; y < ph; y++)
                            for (int x = 0; x < pw; x++)
                            {
                                int sx = Edge(x - Pad, w, wx), sy = Edge(y - Pad, h, wy);
                                int q = (y * pw + x) * 4, r = (sy * w + sx) * 4;
                                p[q] = px[r]; p[q + 1] = px[r + 1]; p[q + 2] = px[r + 2]; p[q + 3] = 255;
                            }
                        Pic.SavePng(Path.Combine(inDir, s.Hash + ".png"), p, pw, ph);
                        meta[s.Hash] = new[] { w, h }; means[s.Hash] = Means(p, pw, ph, 8);
                    }
                    catch (Exception e) { Console.WriteLine(s.Name + ": not handed to Real-ESRGAN (" + e.Message + ")"); }
                }
                bool esrOk = false;
                if (meta.Count > 0)
                {
                    var psi = new ProcessStartInfo(exe, "-i \"" + inDir + "\" -o \"" + outDir + "\" -n realesrgan-x4plus -s 4 -f png -t 100 -j 1:1:2")   // small pieces, one after the other: the PC stays usable
                    { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true, WorkingDirectory = Path.GetDirectoryName(exe) };
                    Process p = null;
                    try { p = Process.Start(psi); }
                    catch (Exception e) { Console.WriteLine("Real-ESRGAN couldn't be started (" + e.Message + "): this batch goes the built-in way."); }   // [hunt] was "Stopped" for the whole pack
                    if (p != null)
                        using (p)
                        {
                            try { p.PriorityClass = ProcessPriorityClass.BelowNormal; } catch { }
                            p.OutputDataReceived += delegate { };
                            p.ErrorDataReceived += delegate { };
                            p.BeginOutputReadLine(); p.BeginErrorReadLine();
                            p.WaitForExit();
                            esrOk = p.ExitCode == 0;
                            if (p.ExitCode != 0) Console.WriteLine("Real-ESRGAN stopped with code " + p.ExitCode + ": this batch goes the built-in way.");
                        }
                }
                foreach (var s in batch)
                {
                    try
                    {
                        byte[] rgb = null;
                        int[] m;
                        string o = Path.Combine(outDir, s.Hash + ".png");
                        // [hunt] Its pictures only when it finished (one that stopped may have left a half-written one), and
                        // one that can't be read goes the built-in way: it was "left as it is", not made at all.
                        byte[] big = null;
                        int ow = 0, oh = 0;
                        if (esrOk && meta.TryGetValue(s.Hash, out m) && File.Exists(o))
                        {
                            try { big = Pic.LoadPng(o, out ow, out oh); }
                            catch (Exception e) { Console.WriteLine(s.Name + ": Real-ESRGAN's picture can't be read (" + e.Message + "): the built-in upscaler makes it"); }
                        }
                        if (big != null && meta.TryGetValue(s.Hash, out m))
                        {
                            int w = m[0], h = m[1];
                            if (ow == (w + 2 * Pad) * 4 && oh == (h + 2 * Pad) * 4 && Broken(means[s.Hash], Means(big, ow, oh, 32))) wrong++;
                            else if (ow == (w + 2 * Pad) * 4 && oh == (h + 2 * Pad) * 4)
                            {
                                int k = PackMaker.Scale(s, scale, max), W = w * 4, H = h * 4;
                                var crop = new byte[W * H * 4];
                                for (int y = 0; y < H; y++) Buffer.BlockCopy(big, ((y + Pad * 4) * ow + Pad * 4) * 4, crop, y * W * 4, W * 4);
                                rgb = k == 4 ? crop : Up.Half(crop, W, H);
                            }
                        }
                        double len; string outName = PackMaker.MakeOne(s, scale, max, dir, own.IsCar(s.Hash), rgb, out len);
                        finished(s, outName, len);
                    }
                    catch (Exception e)
                    {
                        if (!room(new Src[0], 0)) { full = true; break; }   // [hunt] it failed as the drive filled up
                        failed++; Console.WriteLine(s.Name + ": left as it is (" + e.Message + ")");
                    }
                }
            }
            if (wrong > 0) Console.WriteLine(wrong + " textures came back from Real-ESRGAN in wrong colours: the built-in upscaler made those.");
            if (Directory.Exists(work)) { try { Directory.Delete(work, true); } catch { } }
        }
        static int Edge(int i, int n, bool wrap) { if (wrap) { i %= n; return i < 0 ? i + n : i; } return i < 0 ? 0 : i >= n ? n - 1 : i; }
    }

    // ---- liveries: the player's own pictures over a car's textures ------------------------------------------------------
    // GT5\liveries\<livery>\livery.json  {"name": "...", "author": "...", "car": "<car id or words>", "notes": "..."}
    // GT5\liveries\<livery>\<hash>.png    what goes OVER the game's texture of that hash: transparent where the game's own
    //                                    shows through, at the texture's size or 2, 4 or 8 times it.
    // GT5\liveries\<livery>\template\    the game's textures to paint on (made by livery-new; never shared).
    // GT5\liveries\off\<livery>\         kept, not used.
    // livery-make lays each picture over THIS PC's own saved texture (textures\dump: the player's game) and writes the result
    // to textures\replace\(Liveries made here)\. So a shared livery holds only its author's pictures, never the game's.
    static class Liveries
    {
        // "(" first: the game takes the first file it finds for a texture, by folder name, so a livery beats any pack.
        public const string PackName = "(Liveries made here)";
        static readonly Regex HashPng = new Regex(@"^([0-9A-Fa-f]{16})[^\\/]*\.png$", RegexOptions.IgnoreCase);

        static IEnumerable<string> On(Dirs d)
        {
            if (!Directory.Exists(d.Liveries)) yield break;
            var l = Directory.GetDirectories(d.Liveries).Where(x => !Path.GetFileName(x).Equals("off", StringComparison.OrdinalIgnoreCase) && !Path.GetFileName(x).StartsWith(".")).ToList();
            l.Sort(StringComparer.OrdinalIgnoreCase);
            foreach (var x in l) yield return x;
        }

        // The hashes that have a livery picture (HD packs leave them to the livery).
        public static HashSet<string> Hashes(Dirs d)
        {
            var h = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var dir in On(d))
                foreach (var f in Directory.GetFiles(dir, "*.png"))
                {
                    var m = HashPng.Match(Path.GetFileName(f));
                    if (m.Success) h.Add(m.Groups[1].Value.ToUpperInvariant());
                }
            return h;
        }

        public static int New(Dirs d, Args a)
        {
            string name = Files.Clean(a.Get("name", ""));
            if (name == "") name = "My livery " + DateTime.Now.ToString("yyyy-MM-dd HHmm");
            int minutes = a.Int("minutes", 15), scale = a.Int("scale", 2);
            if (scale != 1 && scale != 2 && scale != 4) scale = 2;
            string car = a.Get("car", "");
            Say.Add("start", 0, "New livery");
            var all = Src.All(d.Dump).Where(s => s.Dds && !s.Rect && s.W >= 32 && s.H >= 32).ToList();
            var own = Owners.Load(d);
            List<Src> pick;
            if (car != "") pick = all.Where(s => { string id; return own.Car.TryGetValue(s.Hash, out id) && id.Equals(car, StringComparison.OrdinalIgnoreCase); }).ToList();
            else
            {
                if (all.Count == 0) { Console.WriteLine("No saved car or track textures yet."); Say.Add("skip", -1, "No saved textures yet"); return 2; }
                DateTime newest = all.Max(s => s.Time);
                pick = all.Where(s => (newest - s.Time).TotalMinutes <= minutes).ToList();
            }
            if (pick.Count == 0) { Console.WriteLine("No saved textures for that."); Say.Add("skip", -1, "No textures for that"); return 2; }
            string dir = Path.Combine(d.Liveries, name), tdir = Path.Combine(dir, "template");
            Directory.CreateDirectory(tdir);
            if (!File.Exists(Path.Combine(dir, "livery.json")))
                File.WriteAllText(Path.Combine(dir, "livery.json"), "{\r\n  \"name\": \"" + Json.Esc(name) + "\",\r\n  \"author\": \"\",\r\n  \"car\": \"" + Json.Esc(car) + "\",\r\n  \"notes\": \"\"\r\n}\r\n");
            File.WriteAllText(Path.Combine(dir, "README.txt"),
                "A livery: your own pictures over the game's textures.\r\n\r\n" +
                "template\\ holds the textures the game saved" + (car != "" ? " for car " + car : " in its last " + minutes + " minutes of saving") + ", " + scale + "x bigger, grouped by car\r\n" +
                "where the game said which car they belong to. They are the game's own pictures: keep them to yourself.\r\n\r\n" +
                "1. Open the one to change (a car's body: the big one with the car's sides on it) in a paint program.\r\n" +
                "2. Add a new layer and paint your stickers on it. Hide the template layer.\r\n" +
                "3. Export the new layer alone, with its transparency, as a PNG in THIS folder (not in template), named as the\r\n" +
                "   template is (the first 16 characters must stay), at the template's size (or 1, 2, 4 or 8 times the game's size, up to 8192 a side).\r\n" +
                "4. Launcher > Mods > Make liveries. The game shows it from its next start.\r\n" +
                "What is clear in your picture stays the game's own. Share the livery with Share a livery: only your\r\n" +
                "pictures and livery.json go in the zip.\r\n");
            int n = 0, ok = 0;
            foreach (var s in pick)
            {
                string id; own.Car.TryGetValue(s.Hash, out id);
                string sub = id != null ? Path.Combine(tdir, "car " + id) : tdir;
                Directory.CreateDirectory(sub);
                try
                {
                    int w, h, fmt;
                    byte[] px = Pic.Load(s.Path, out w, out h, out fmt);
                    int k = TemplateScale(w, h, scale);   // [hunt] never over what the game takes
                    if (k > 1)
                    {
                        bool wx = Kind.Tiles(px, w, h, true), wy = Kind.Tiles(px, w, h, false);
                        int alpha = Kind.Alpha(px, w, h, id != null);
                        px = Up.Builtin(px, w, h, k, wx, wy, Kind.Normal(px, w, h), alpha, true, true);
                        w *= k; h *= k;
                    }
                    Pic.SavePng(Path.Combine(sub, s.Hash + "_" + s.W + "x" + s.H + ".png"), px, w, h);
                    ok++;
                }
                catch (Exception e) { Console.WriteLine(s.Name + ": no template (" + e.Message + ")"); }   // [hunt] one bad file doesn't stop the rest
                n++;
                Say.Add("make", 100.0 * n / pick.Count * 0.99, "Templates: " + n + " of " + pick.Count);
            }
            Console.WriteLine(ok + " templates in " + tdir);
            Console.WriteLine("LIVERY_DIR " + dir);
            Say.Add("done", 100, ok + " templates");
            return 0;
        }

        public static int Make(Dirs d, Args a)
        {
            Say.Add("start", 0, "Liveries");
            string outDir = Path.Combine(d.Replace, PackName), offOut = Path.Combine(d.Off, PackName);
            if (!Directory.Exists(outDir) && Directory.Exists(offOut)) outDir = offOut;
            Directory.CreateDirectory(outDir);
            Files.DeleteTmp(outDir);
            var dump = Src.All(d.Dump).ToDictionary(s => s.Hash, s => s, StringComparer.OrdinalIgnoreCase);
            var own = Owners.Load(d);
            var made = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            var keep = new HashSet<string>(StringComparer.OrdinalIgnoreCase) { "pack.txt" };
            var dirs = On(d).ToList();
            int n = 0, missing = 0, bad = 0, total = dirs.Sum(x => Directory.GetFiles(x, "*.png").Length);
            var sb = new StringBuilder("# Made on this PC by GT5TexPack from GT5\\liveries over this game's own textures. Never share this folder.\r\nsettings liveries tool " + PackMaker.Tool + "\r\n");
            foreach (var dir in dirs)
                foreach (var f in Directory.GetFiles(dir, "*.png").OrderBy(x => x, StringComparer.OrdinalIgnoreCase))
                {
                    var m = HashPng.Match(Path.GetFileName(f));
                    if (!m.Success) continue;
                    string hash = m.Groups[1].Value.ToUpperInvariant();
                    n++;
                    Say.Add("make", 100.0 * n / Math.Max(1, total) * 0.99, "Liveries: " + n + " of " + total);
                    if (made.Contains(hash)) { Console.WriteLine(f + ": another livery already covers that texture (the first by name is used)."); continue; }
                    Src s;
                    if (!dump.TryGetValue(hash, out s)) { missing++; Console.WriteLine(f + ": the game hasn't saved texture " + hash + " on this PC yet: tick Save the game's textures and show that car once."); continue; }
                    try
                    {
                        int w, h, fmt, ow, oh;
                        byte[] baseP = Pic.Load(s.Path, out w, out h, out fmt);
                        byte[] over = Pic.LoadPng(f, out ow, out oh, StoreMax);
                        string why = SizeProblem(w, h, ow, oh);
                        if (why != null) throw new InvalidDataException(why);
                        int k = ow / w;
                        // [hunt] the game draws a texel-read texture's file only at its own size (rsx_live_draw.c ld_tp_take)
                        if (s.Rect && k != 1) throw new InvalidDataException("it is " + ow + "x" + oh + ": the game reads this texture by texel, so only its own size " + w + "x" + h + " shows");
                        double len;
                        string name = Lay(s, baseP, w, h, over, ow, oh, own.IsCar(hash), outDir, out len);
                        keep.Add(name); made.Add(hash);
                        sb.Append("done ").Append(hash).Append(' ').Append(name).Append(" from ").Append(Path.GetFileName(dir)).Append("\r\n");
                    }
                    catch (Exception e) { bad++; Console.WriteLine(f + ": not used (" + e.Message + ")"); }
                }
            foreach (var f in Directory.GetFiles(outDir)) if (!keep.Contains(Path.GetFileName(f))) { try { File.Delete(f); } catch { } }
            File.WriteAllText(Path.Combine(outDir, "pack.txt"), sb.ToString());
            // An HD pack's own file for a texture a livery covers would be the second file for it: it goes.
            PackMaker.LeaveTo(d, made, "livery");
            if (outDir == offOut)
            {
                try { Directory.Move(offOut, Path.Combine(d.Replace, PackName)); } catch { }
            }
            Console.WriteLine(made.Count + " textures with a livery" + (missing > 0 ? ", " + missing + " waiting for the game to save their texture" : "") + (bad > 0 ? ", " + bad + " not used (above)" : "") + ".");
            Say.Add("done", 100, made.Count + " livery textures");
            return 0;
        }

        // [hunt] The game's texture store takes textures up to 8192 a side (rsx_texpack.c refuses a bigger file: "bigger
        // than 8192"), so a livery made 8 times a 2048 texture, or a template 4 times a 4096 one, never showed.
        public const int StoreMax = 8192;
        public static string SizeProblem(int w, int h, int ow, int oh)
        {
            int k = w > 0 ? ow / w : 0;
            if (k < 1 || k > 8 || (k & (k - 1)) != 0 || ow != w * k || oh != h * k)
                return "it is " + ow + "x" + oh + ": it has to be the texture's size " + w + "x" + h + " or 2, 4 or 8 times it";
            if (ow > StoreMax || oh > StoreMax)
                return "it is " + ow + "x" + oh + ": the game takes textures up to " + StoreMax + " a side (" + (StoreMax / Math.Max(w, h)) + " times this one at most)";
            return null;
        }
        // The size a template is made at: scale times the texture's, halved until it fits the store.
        public static int TemplateScale(int w, int h, int scale)
        {
            int k = scale;
            while (k > 1 && ((long)w * k > StoreMax || (long)h * k > StoreMax)) k /= 2;
            return k;
        }

        // One picture laid over the game's texture and written as the game reads it.
        public static string Lay(Src s, byte[] baseP, int w, int h, byte[] over, int ow, int oh, bool car, string outDir, out double len)
        {
            int k = ow / w, alpha = Kind.Alpha(baseP, w, h, car);
            bool cut = Kind.Cut(baseP, w, h, s.Bc, car);
            if (k > 1) baseP = Up.Builtin(baseP, w, h, k, Kind.Tiles(baseP, w, h, true), Kind.Tiles(baseP, w, h, false), false, alpha, s.Dds, true);
            Over(baseP, over);
            return PackMaker.Write(s.Hash, s.Bc, baseP, ow, oh, cut, outDir, "livery", out len);
        }
        // The picture a livery has for a texture, null for none.
        public static string PictureOf(string dir, string hash)
        {
            if (Directory.Exists(dir)) foreach (var f in Directory.GetFiles(dir, "*.png").OrderBy(x => x, StringComparer.OrdinalIgnoreCase)) { var m = HashPng.Match(Path.GetFileName(f)); if (m.Success && m.Groups[1].Value.Equals(hash, StringComparison.OrdinalIgnoreCase)) return f; }
            return null;
        }

        // The livery picture over the game's: straight alpha "over" on the colour; the texture's own alpha stays (it may be
        // a cut-out or a mask the game reads).
        static void Over(byte[] b, byte[] o)
        {
            for (int i = 0; i < b.Length; i += 4)
            {
                int a = o[i + 3];
                if (a == 0) continue;
                for (int k = 0; k < 3; k++) b[i + k] = (byte)((o[i + k] * a + b[i + k] * (255 - a) + 127) / 255);
            }
        }

        public static int Zip(Dirs d, Args a)
        {
            string name = Files.Clean(a.Get("name", "")), outZip = a.Get("out", "");
            string dir = Path.Combine(d.Liveries, name);
            if (name == "" || !Directory.Exists(dir)) { Console.WriteLine("No livery " + name + " in " + d.Liveries); return 1; }
            if (outZip == "") outZip = Path.Combine(d.Liveries, name + ".zip");
            Say.Add("start", 0, "Sharing " + name);
            var files = Directory.GetFiles(dir).Where(f => f.EndsWith(".png", StringComparison.OrdinalIgnoreCase) || Path.GetFileName(f).Equals("livery.json", StringComparison.OrdinalIgnoreCase)).ToList();
            if (!files.Any(f => f.EndsWith(".png", StringComparison.OrdinalIgnoreCase))) { Console.WriteLine("This livery has no pictures of its own yet (only templates)."); Say.Add("skip", -1, "No pictures yet"); return 2; }
            string tmp = outZip + ".tmp";
            if (File.Exists(tmp)) File.Delete(tmp);
            using (var z = ZipFile.Open(tmp, ZipArchiveMode.Create))
                foreach (var f in files) z.CreateEntryFromFile(f, "livery/" + Path.GetFileName(f), CompressionLevel.Optimal);
            Files.Replace(tmp, outZip);
            Console.WriteLine("Wrote " + outZip + " (" + files.Count + " files: your pictures and livery.json; no templates, nothing of the game's).");
            Say.Add("done", 100, "Saved the zip");
            return 0;
        }

        public static int Install(Dirs d, Args a)
        {
            string zip = a.Free.Count > 0 ? a.Free[0] : a.Get("zip", "");
            if (zip == "" || !File.Exists(zip)) { Console.WriteLine("No zip " + zip); return 1; }
            Say.Add("start", 0, "Installing a livery");
            string name = Files.Clean(Path.GetFileNameWithoutExtension(zip));
            using (var z = ZipFile.OpenRead(zip))
            {
                var js = z.Entries.FirstOrDefault(e => e.Name.Equals("livery.json", StringComparison.OrdinalIgnoreCase));
                if (js != null) { string n2 = Files.Clean(Json.Str(ReadSmall(js), "name")); if (n2 != "") name = n2; }
                if (name == "") name = "Livery";
                string dir = Path.Combine(d.Liveries, name);
                if (Directory.Exists(dir)) { Console.WriteLine("A livery named " + name + " is there already: remove it first or rename the zip."); Say.Add("fail", -1, "A livery of that name is there"); return 1; }
                int n;
                try { n = Unpack(z, "", dir, new[] { ".png", ".json", ".txt" }, false); }
                catch { try { if (Directory.Exists(dir)) Directory.Delete(dir, true); } catch { } throw; }   // [hunt] nothing half-installed
                if (n == 0) { Directory.Delete(dir, true); Console.WriteLine("This zip has no livery pictures in it."); Say.Add("fail", -1, "No livery in the zip"); return 1; }
                Console.WriteLine("Installed " + n + " files in " + dir);
            }
            return Make(d, a);
        }

        // Files of a zip below prefix ("" = anywhere; the folders are flattened to their name), allowed endings only,
        // nothing outside dir. Returns how many.
        public static int Unpack(ZipArchive z, string prefix, string dir, string[] ext, bool keepTree)
        {
            int n = 0;
            string full = Path.GetFullPath(dir).TrimEnd('\\') + "\\";
            foreach (var e in z.Entries)
            {
                if (e.Name == "" || e.Length > (512L << 20)) continue;
                string p = e.FullName.Replace('\\', '/');
                if (prefix != "")
                {
                    if (!p.StartsWith(prefix, StringComparison.OrdinalIgnoreCase)) continue;
                    p = p.Substring(prefix.Length);
                    if (!keepTree && p.Contains("/")) continue;   // only the files right in that folder
                }
                if (!ext.Any(x => p.EndsWith(x, StringComparison.OrdinalIgnoreCase))) continue;
                string rel = keepTree ? p.Replace('/', '\\') : Path.GetFileName(p);
                if (rel.Contains("..") || rel.Contains(":")) continue;
                if (rel.Split('\\').Any(Files.Device)) continue;   // [hunt] CON.png, nul\x.png: Windows' devices
                string to = Path.GetFullPath(Path.Combine(dir, rel));
                if (!to.StartsWith(full, StringComparison.OrdinalIgnoreCase)) continue;
                Directory.CreateDirectory(Path.GetDirectoryName(to));
                Extract(e, to);
                n++;
            }
            return n;
        }

        // [hunt] What one zip (a livery, a theme) may put on the disk in a run: 20,000 files, 8 GB, and 2 GB of the drive
        // always left free. A file is copied up to the size its entry says and no further: .NET Framework's ZipArchive
        // doesn't hold a deflated entry to it, so a few MB made to unpack to gigabytes (a "zip bomb") filled the drive.
        // Any of these stops the install with a plain reason (the caller takes out what it had put in).
        public const int MaxFiles = 20000;
        public const long MaxBytes = 8L << 30, KeepFree = 2L << 30;
        static int s_files;
        static long s_bytes;
        static void Extract(ZipArchiveEntry e, string to)
        {
            if (++s_files > MaxFiles) throw new InvalidDataException("the zip has more than " + MaxFiles + " files: nothing more is unpacked");
            if (s_bytes + e.Length > MaxBytes) throw new InvalidDataException("the zip unpacks to more than " + (MaxBytes >> 30) + " GB: nothing more is unpacked");
            long free = Files.FreeBytes(to);
            if (free >= 0 && free - e.Length < KeepFree)
                throw new IOException("not enough space on the drive (it would have less than " + (KeepFree >> 30) + " GB free): nothing more is unpacked");
            string tmp = to + ".tmp";
            try
            {
                using (var src = e.Open())
                using (var dst = new FileStream(tmp, FileMode.Create, FileAccess.Write))
                {
                    var buf = new byte[1 << 16];
                    long got = 0;
                    int k;
                    while ((k = src.Read(buf, 0, buf.Length)) > 0)
                    {
                        got += k;
                        if (got > e.Length) throw new InvalidDataException(e.FullName + " holds more than the zip says (a damaged or made-up zip): nothing more is unpacked");
                        dst.Write(buf, 0, k);
                    }
                    if (got != e.Length) throw new InvalidDataException(e.FullName + " is cut short in the zip");
                }
                Files.Replace(tmp, to);
                s_bytes += e.Length;
            }
            catch { try { File.Delete(tmp); } catch { } throw; }
        }

        // [hunt] A small text file of a zip (livery.json, theme.json): at most 1 MB, or an error.
        public static string ReadSmall(ZipArchiveEntry e)
        {
            if (e.Length > (1L << 20)) throw new InvalidDataException(e.Name + " in the zip is bigger than 1 MB: not a livery or theme file");
            using (var s = e.Open())
            {
                var ms = new MemoryStream();
                var buf = new byte[1 << 16];
                int k;
                while ((k = s.Read(buf, 0, buf.Length)) > 0)
                {
                    if (ms.Length + k > (1L << 20)) throw new InvalidDataException(e.Name + " in the zip is bigger than 1 MB: not a livery or theme file");
                    ms.Write(buf, 0, k);
                }
                return new StreamReader(new MemoryStream(ms.ToArray()), Encoding.UTF8, true).ReadToEnd();
            }
        }
    }

    // ---- theme packs ---------------------------------------------------------------------------------------------------------
    // One zip: theme.json {"name", "author", "description"}, and any of
    //   textures\  pictures in place of the game's (menu pictures, say), named by the game's hash as in section 2 of
    //              MODDING.md: they go to textures\replace\Theme - <name>\ (a pack with its own tick)
    //   liveries\<livery>\  liveries as above: they go to GT5\liveries\<name> - <livery>\ and are made at once
    //   music\menu, music\race, music\slideshow, music\prerace, music\postrace, music\finish: songs for each situation
    //              (GT5_MUSIC_*_DIR); they stay in GT5\themes\<name>\music and the launcher asks whether to use them.
    // theme-install writes "THEME_MUSIC <situation> <folder>" lines for the launcher. Nothing of anyone else's goes in a
    // theme you share: only your own pictures and music you may hand on.
    static class Themes
    {
        // The folders of GT5\src\gt5_music.cpp: music\<situation> -> GT5_MUSIC_<SITUATION>_DIR.
        public static readonly string[] Situations = { "menu", "race", "slideshow", "prerace", "postrace", "finish", "dealer", "usedcar", "tuning", "gtauto", "reward" };
        static readonly string[] Music = { ".mp3", ".ogg", ".flac", ".wav", ".m4a", ".aac", ".wma", ".opus" };

        public static int Install(Dirs d, Args a)
        {
            string zip = a.Free.Count > 0 ? a.Free[0] : a.Get("zip", "");
            if (zip == "" || !File.Exists(zip)) { Console.WriteLine("No zip " + zip); return 1; }
            Say.Add("start", 0, "Installing a theme");
            using (var z = ZipFile.OpenRead(zip))
            {
                var js = z.Entries.FirstOrDefault(e => e.Name.Equals("theme.json", StringComparison.OrdinalIgnoreCase));
                if (js == null) { Console.WriteLine("This zip has no theme.json: it isn't a theme pack (MODDING.md, Theme packs)."); Say.Add("fail", -1, "Not a theme pack"); return 1; }
                string root = js.FullName.Substring(0, js.FullName.Length - js.Name.Length);
                string json = Liveries.ReadSmall(js);
                string name = Files.Clean(Json.Str(json, "name"));
                if (name == "") name = Files.Clean(Path.GetFileNameWithoutExtension(zip));
                string dir = Path.Combine(d.Themes, name);
                if (Directory.Exists(dir)) { Console.WriteLine("A theme named " + name + " is there already: remove it first."); Say.Add("fail", -1, "That theme is there already"); return 1; }
                string texDir = Path.Combine(d.Replace, "Theme - " + name);
                int tex = 0, liv = 0, songs = 0;
                var lnames = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                var music = new List<string>();
                var had = new HashSet<string>(StringComparer.OrdinalIgnoreCase);   // folders there before: never taken out below
                if (Directory.Exists(texDir)) had.Add(Path.GetFullPath(texDir));
                if (Directory.Exists(d.Liveries)) foreach (var l in Directory.GetDirectories(d.Liveries)) had.Add(Path.GetFullPath(l));
                try
                {
                    Directory.CreateDirectory(dir);
                    File.WriteAllText(Path.Combine(dir, "theme.json"), json);
                    tex = Liveries.Unpack(z, root + "textures/", texDir, new[] { ".png", ".dds" }, true);
                    foreach (var e in z.Entries)
                    {
                        string p = e.FullName.Replace('\\', '/');
                        if (e.Name == "" || !p.StartsWith(root + "liveries/", StringComparison.OrdinalIgnoreCase)) continue;
                        var parts = p.Substring(root.Length).Split('/');
                        if (parts.Length == 3) lnames.Add(parts[1]);
                    }
                    foreach (var ln in lnames)
                        liv += Liveries.Unpack(z, root + "liveries/" + ln + "/", Path.Combine(d.Liveries, Files.Clean(name + " - " + ln)), new[] { ".png", ".json", ".txt" }, false);
                    foreach (var s in Situations)
                    {
                        int n = Liveries.Unpack(z, root + "music/" + s + "/", Path.Combine(dir, "music", s), Music, false);
                        if (n > 0) { songs += n; music.Add(s); }
                    }
                }
                catch
                {
                    // [hunt] A zip refused half way (too big, a zip bomb, the drive full): nothing of it stays.
                    foreach (var f in new[] { dir, texDir }.Concat(lnames.Select(ln => Path.Combine(d.Liveries, Files.Clean(name + " - " + ln)))))
                        try { if (Directory.Exists(f) && !had.Contains(Path.GetFullPath(f))) Directory.Delete(f, true); } catch { }
                    throw;
                }
                if (tex > 0)
                {
                    // The theme's pictures win over a made-bigger copy of the same texture (PackMaker.LeaveTo).
                    var hs = new List<string>();
                    foreach (var f in Directory.EnumerateFiles(texDir, "*", SearchOption.AllDirectories))
                    {
                        var m = Regex.Match(Path.GetFileName(f), "^([0-9A-Fa-f]{16})");
                        if (m.Success) hs.Add(m.Groups[1].Value.ToUpperInvariant());
                    }
                    PackMaker.LeaveTo(d, hs, "theme");
                }
                foreach (var s in music) Console.WriteLine("THEME_MUSIC " + s + " " + Path.Combine(dir, "music", s));
                // [hunt] The livery folders it made, by name, so theme-remove takes out those and no others (it took every
                // "<theme> - *" folder: a player's own livery named that way, or another theme's whose name starts so).
                var made = lnames.Select(ln => Files.Clean(name + " - " + ln)).Where(n => n != "" && !had.Contains(Path.GetFullPath(Path.Combine(d.Liveries, n))))
                                 .Distinct(StringComparer.OrdinalIgnoreCase).Select(n => "livery " + n + "\r\n");
                File.WriteAllText(Path.Combine(dir, "installed.txt"), "textures " + tex + "\r\nliveries " + liv + "\r\nsongs " + songs + "\r\nliveries listed\r\n" + string.Concat(made));
                Console.WriteLine("Theme " + name + ": " + tex + " pictures, " + liv + " livery files, " + songs + " songs.");
                if (tex == 0 && liv == 0 && songs == 0) { Directory.Delete(dir, true); Console.WriteLine("Nothing in it this port uses."); Say.Add("fail", -1, "Nothing usable in it"); return 1; }
                if (liv > 0) Liveries.Make(d, a);
                Console.WriteLine("THEME_DIR " + dir);
                Say.Add("done", 100, "Theme installed");
            }
            return 0;
        }

        public static int Remove(Dirs d, Args a)
        {
            string name = Files.Clean(a.Get("name", ""));
            if (name == "") { Console.WriteLine("--name <theme>"); return 1; }
            Say.Add("start", 0, "Removing " + name);
            string dir = Path.Combine(d.Themes, name);
            if (!File.Exists(Path.Combine(dir, "theme.json"))) { Console.WriteLine("No theme " + name); Say.Add("skip", -1, "No such theme"); return 2; }
            foreach (var s in Situations) Console.WriteLine("THEME_MUSIC_GONE " + s + " " + Path.Combine(dir, "music", s));
            // [hunt] The livery folders the install made (installed.txt), read before the theme's folder goes.
            bool listed = false;
            var mine = new List<string>();
            try
            {
                foreach (var l in File.ReadAllLines(Path.Combine(dir, "installed.txt")))
                {
                    if (l.Trim() == "liveries listed") listed = true;
                    else if (l.StartsWith("livery ")) { string n = Files.Clean(l.Substring(7)); if (n != "") mine.Add(n); }
                }
            }
            catch { }
            Directory.Delete(dir, true);
            foreach (var root in new[] { d.Replace, d.Off })
            {
                string t = Path.Combine(root, "Theme - " + name);
                if (Directory.Exists(t)) Directory.Delete(t, true);
            }
            bool liv = false;
            if (Directory.Exists(d.Liveries))
            {
                // a theme installed before the list was kept (v0.1.248): its "<theme> - *" folders, as then
                var gone = listed ? mine.Select(n => Path.Combine(d.Liveries, n)).Where(Directory.Exists).ToList()
                                  : Directory.GetDirectories(d.Liveries, Files.Clean(name + " - ") + "*").ToList();
                foreach (var l in gone) { Directory.Delete(l, true); liv = true; }
            }
            if (liv) Liveries.Make(d, a);
            Say.Add("done", 100, "Theme removed");
            return 0;
        }

        public static int List(Dirs d)
        {
            if (!Directory.Exists(d.Themes)) return 0;
            foreach (var t in Directory.GetDirectories(d.Themes))
                if (File.Exists(Path.Combine(t, "theme.json"))) Console.WriteLine("THEME " + Path.GetFileName(t));
            return 0;
        }
    }

    // Just enough JSON for theme.json / livery.json: one string field, and escaping.
    static class Json
    {
        public static string Str(string json, string key)
        {
            var m = Regex.Match(json ?? "", "\"" + Regex.Escape(key) + "\"\\s*:\\s*\"((?:[^\"\\\\]|\\\\.)*)\"");
            if (!m.Success) return "";
            return Regex.Unescape(m.Groups[1].Value);
        }
        public static string Esc(string s) { return (s ?? "").Replace("\\", "\\\\").Replace("\"", "\\\""); }
    }

    // ---- selftest: test textures of its own (nothing of the game's), every step checked ------------------------------------
    static class SelfTest
    {
        static int fails;
        static void Check(bool ok, string what) { Console.WriteLine((ok ? "PASS " : "FAIL ") + what); if (!ok) fails++; }

        delegate void Paint(int x, int y, byte[] o, int at);
        static byte[] Make(int w, int h, Paint p)
        {
            var o = new byte[w * h * 4];
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) p(x, y, o, (y * w + x) * 4);
            return o;
        }
        static byte C(double v) { return (byte)Math.Max(0, Math.Min(255, (int)Math.Round(v))); }

        // As the game's dump writes one: DXT data with no mip levels.
        static void DumpDds(string dir, string hash, byte[] rgba, int w, int h, int fmt)
        {
            var enc = Bc.Encode(rgba, w, h, fmt);
            Pic.SaveDds(Path.Combine(dir, hash + "_" + w + "x" + h + "_" + (fmt == Pic.BC1 ? "dxt1" : "dxt5") + ".dds"), new List<byte[]> { enc }, w, h, fmt);
        }

        static double Psnr(byte[] a, byte[] b, int ch)
        {
            double se = 0; long n = 0;
            for (int i = 0; i < a.Length; i += 4) for (int k = 0; k < ch; k++) { double d = a[i + k] - b[i + k]; se += d * d; n++; }
            return se == 0 ? 99 : 10 * Math.Log10(255.0 * 255.0 / (se / n));
        }
        static byte[] Down(byte[] p, int w, int h, int s)
        {
            int W = w / s, H = h / s;
            var o = new byte[W * H * 4];
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) for (int k = 0; k < 4; k++)
                    {
                        int sum = 0;
                        for (int j = 0; j < s; j++) for (int i = 0; i < s; i++) sum += p[((y * s + j) * w + x * s + i) * 4 + k];
                        o[(y * W + x) * 4 + k] = (byte)((sum + s * s / 2) / (s * s));
                    }
            return o;
        }
        static string Sha(string f) { using (var s = System.Security.Cryptography.SHA256.Create()) return BitConverter.ToString(s.ComputeHash(File.ReadAllBytes(f))); }
        static List<int[]> DdsLevels(string f, out int w, out int h, out int fmt, out int mips)
        {
            var b = File.ReadAllBytes(f);
            h = BitConverter.ToInt32(b, 12); w = BitConverter.ToInt32(b, 16); mips = BitConverter.ToInt32(b, 28);
            fmt = BitConverter.ToUInt32(b, 84) == 0x31545844u ? Pic.BC1 : Pic.BC3;
            var l = new List<int[]>(); int off = 128, mw = w, mh = h, bs = fmt == Pic.BC1 ? 8 : 16;
            for (int m = 0; m < mips; m++) { int n = ((mw + 3) / 4) * ((mh + 3) / 4) * bs; l.Add(new[] { off, mw, mh, n }); off += n; mw = Math.Max(1, mw / 2); mh = Math.Max(1, mh / 2); }
            if (off != b.Length) l = null;
            return l;
        }
        static byte[] DdsLevel(string f, int[] lv, int fmt) { var b = File.ReadAllBytes(f); return Bc.Decode(b, lv[0], lv[1], lv[2], fmt); }

        public static int Run(Args a)
        {
            // --keep <dir>: there, and kept; --keep alone: kept in %TEMP% (never a folder named "1" where it was started)
            string keep = a.Get("keep", "");
            string root = keep != "" && keep != "1" ? Path.GetFullPath(keep) : Path.Combine(Path.GetTempPath(), "gt5texpack_selftest");
            if (Directory.Exists(root)) Directory.Delete(root, true);
            string gt5 = Path.Combine(root, "GT5"), dump = Path.Combine(gt5, "textures", "dump");
            Directory.CreateDirectory(dump);
            var sw = Stopwatch.StartNew();

            // 1. BC round trips
            var grad = Make(256, 256, delegate (int x, int y, byte[] o, int i) { o[i] = (byte)x; o[i + 1] = (byte)y; o[i + 2] = C(128 + 100 * Math.Sin(x * 0.05) * Math.Cos(y * 0.07)); o[i + 3] = C(255 * (x + y) / 510.0); });
            var opq = (byte[])grad.Clone(); for (int i = 3; i < opq.Length; i += 4) opq[i] = 255;
            // A rough surface gets finer grain of its own, letters and plain paint none.
            var rnd = new Random(3); var rough = new byte[128 * 128 * 4]; var print = new byte[128 * 128 * 4];
            for (int i = 0; i < 128 * 128; i++)
            {
                byte v = C(110 + 34 * (rnd.NextDouble() + rnd.NextDouble() - 1)), u = (byte)((i % 128) / 9 % 2 == 0 && (i / 128) % 40 < 26 ? 255 : 30);
                for (int k = 0; k < 3; k++) { rough[i * 4 + k] = v; print[i * 4 + k] = u; } rough[i * 4 + 3] = print[i * 4 + 3] = 255;
            }
            var ra = Up.Builtin(rough, 128, 128, 2, true, true, false, 0, false, false); var rb = Up.Builtin(rough, 128, 128, 2, true, true, false, 0, false, true); var pb = Up.Builtin(print, 128, 128, 2, false, false, false, 0, false, true);
            double fa = 0, fb = 0; int off = 0; for (int i = 0; i < 256 * 256 - 1; i++) { fa += Math.Abs(ra[i * 4] - ra[i * 4 + 4]); fb += Math.Abs(rb[i * 4] - rb[i * 4 + 4]); }
            for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) { byte v = pb[(y * 256 + x) * 4]; int near = x / 2 % 9; if (near > 1 && near < 7 && y / 2 % 40 > 27 && y / 2 % 40 < 38 && v != 30) off++; }
            Check(fb > fa * 1.4, "a rough surface gets finer grain (" + (fb / fa).ToString("0.00") + " times the detail)"); Check(off == 0, "letters and plain paint get none (" + off + ")");
            double p1 = Psnr(opq, Bc.Decode(Bc.Encode(opq, 256, 256, Pic.BC1), 0, 256, 256, Pic.BC1), 3);
            double p3 = Psnr(grad, Bc.Decode(Bc.Encode(grad, 256, 256, Pic.BC3), 0, 256, 256, Pic.BC3), 4);
            Check(p1 > 33, "BC1 round trip of a smooth picture: " + p1.ToString("0.0") + " dB (over 33)");
            Check(p3 > 33, "BC3 round trip with alpha: " + p3.ToString("0.0") + " dB (over 33)");
            var e1 = Bc.Encode(grad, 256, 256, Pic.BC1);
            Check(Sha2(e1) == Sha2(Bc.Encode(grad, 256, 256, Pic.BC1)), "BC encoding is the same every time");

            // 2. test textures in the dump, named as the game names them
            const string HT = "1111111111111111", HA = "2222222222222222", HC = "3333333333333333", HN = "4444444444444444",
                         HU = "5555555555555555", HR = "6666666666666666", HS = "7777777777777777", HG = "8888888888888888";
            var tile = Make(256, 256, delegate (int x, int y, byte[] o, int i)
            {   // tiles: whole periods across the texture
                double v = Math.Sin(x * 2 * Math.PI / 64) * Math.Cos(y * 2 * Math.PI / 32);
                o[i] = C(120 + 90 * v); o[i + 1] = C(100 + 60 * Math.Sin((x + y) * 2 * Math.PI / 128)); o[i + 2] = C(80 + 40 * v); o[i + 3] = 255;
            });
            DumpDds(dump, HT, tile, 256, 256, Pic.BC1);
            var alpha = Make(256, 128, delegate (int x, int y, byte[] o, int i) { o[i] = C(200 - x / 2); o[i + 1] = C(50 + y); o[i + 2] = 90; o[i + 3] = C(x); });
            DumpDds(dump, HA, alpha, 256, 128, Pic.BC3);
            var fence = Make(128, 128, delegate (int x, int y, byte[] o, int i)
            {   // a wire fence: diagonal wires, clear between
                bool wire = ((x + y) % 16) < 3 || ((x - y + 256) % 16) < 3;
                o[i] = wire ? (byte)160 : (byte)0; o[i + 1] = wire ? (byte)160 : (byte)0; o[i + 2] = wire ? (byte)170 : (byte)0; o[i + 3] = wire ? (byte)255 : (byte)0;
            });
            DumpDds(dump, HC, fence, 128, 128, Pic.BC1);
            var nrm = Make(128, 128, delegate (int x, int y, byte[] o, int i)
            {
                double dx = Math.Cos(x * 2 * Math.PI / 32) * 0.5, dy = Math.Cos(y * 2 * Math.PI / 32) * 0.5, l = Math.Sqrt(dx * dx + dy * dy + 1);
                o[i] = C((dx / l + 1) * 127.5); o[i + 1] = C((dy / l + 1) * 127.5); o[i + 2] = C((1 / l + 1) * 127.5); o[i + 3] = 255;
            });
            DumpDds(dump, HN, nrm, 128, 128, Pic.BC3);
            var ui = Make(64, 64, delegate (int x, int y, byte[] o, int i) { bool on = (x / 8 + y / 8) % 2 == 0 && x > 4 && x < 60; o[i] = on ? (byte)255 : (byte)20; o[i + 1] = on ? (byte)220 : (byte)20; o[i + 2] = 30; o[i + 3] = on ? (byte)255 : (byte)40; });
            Pic.SavePng(Path.Combine(dump, HU + "_64x64_a8r8g8b8.png"), ui, 64, 64);
            Pic.SavePng(Path.Combine(dump, HR + "_64x32_a8r8g8b8_rect.png"), Make(64, 32, delegate (int x, int y, byte[] o, int i) { o[i] = (byte)x; o[i + 3] = 255; }), 64, 32);
            Pic.SavePng(Path.Combine(dump, HS + "_8x8_a8r8g8b8.png"), Make(8, 8, delegate (int x, int y, byte[] o, int i) { o[i] = 9; o[i + 3] = 255; }), 8, 8);
            var ramp = Make(128, 64, delegate (int x, int y, byte[] o, int i) { o[i] = C(x * 2); o[i + 1] = C(255 - x * 2); o[i + 2] = C(y * 4); o[i + 3] = 255; });   // doesn't tile
            DumpDds(dump, HG, ramp, 128, 64, Pic.BC1);
            File.WriteAllText(Path.Combine(dump, "owners.txt"), "T " + HT + " 00010001 hq\nT " + HG + " 00010002 hq\nP 00010001\n");
            Check(Kind.Tiles(tile, 256, 256, true) && Kind.Tiles(tile, 256, 256, false), "the tiling texture is seen to tile both ways");
            Check(!Kind.Tiles(ramp, 128, 64, true), "the ramp is seen not to tile across");
            Check(Kind.Normal(nrm, 128, 128) && !Kind.Normal(tile, 256, 256), "the normal map is seen as one (and the other is not)");
            Check(Kind.Alpha(fence, 128, 128, false) == 1 && Kind.Alpha(alpha, 256, 128, false) == 2 && Kind.Alpha(tile, 256, 256, false) == 0 && Kind.Alpha(fence, 128, 128, true) == 2, "cut-out, smooth and no alpha are told apart, and a car has no cut-outs");

            // 3. make x2 and x4
            var argsBase = new List<string> { "--gt5", gt5 };
            var d = Dirs.From(new Args(new[] { "x", "--gt5", gt5 }, 1));
            Check(PackMaker.Make(d, new Args(new[] { "make", "--gt5", gt5, "--scale", "2" }, 1)) == 0, "make x2 ran");
            string p2 = Path.Combine(d.Replace, "HD pack x2");
            foreach (var h in new[] { HT, HA, HC, HN, HG })
                Check(Directory.GetFiles(p2, h + "_*.dds").Length == 1, "x2 has a DDS for " + h);
            Check(Directory.GetFiles(p2, HU + "_*.png").Length == 1, "x2 has a PNG for the 32-bit texture");
            Check(Directory.GetFiles(p2, HR + "*").Length == 0 && Directory.GetFiles(p2, HS + "*").Length == 0, "the texel-read and the tiny texture are left out");
            foreach (var f in Directory.GetFiles(p2, "*.dds"))
            {
                int w, h, fmt, mips;
                var lv = DdsLevels(f, out w, out h, out fmt, out mips);
                int full = 1; { int mw = w, mh = h; while (mw > 1 || mh > 1) { mw = Math.Max(1, mw / 2); mh = Math.Max(1, mh / 2); full++; } }
                Check(lv != null && mips == full, Path.GetFileName(f) + ": " + mips + " levels, the whole chain, file size right");
            }
            // faithful: the x2 top level averaged back down is close to the source
            Func<string, byte[], int, int, int, double> back = delegate (string hash, byte[] src, int w, int h, int ch)
            {
                string f = Directory.GetFiles(p2, hash + "_*.dds")[0];
                int W, H, fmt, mips; var lv = DdsLevels(f, out W, out H, out fmt, out mips);
                var top = DdsLevel(f, lv[0], fmt);
                var srcDec = Bc.Decode(Bc.Encode(src, w, h, fmt == Pic.BC1 ? Pic.BC1 : Pic.BC3), 0, w, h, fmt);
                return Psnr(Down(top, W, H, 2), srcDec, ch);
            };
            double bt = back(HT, tile, 256, 256, 3), bg = back(HG, ramp, 128, 64, 3), ba = back(HA, alpha, 256, 128, 4);
            Check(bt > 30, "x2 of the tiling texture averaged back: " + bt.ToString("0.0") + " dB (over 30)");
            Check(bg > 30, "x2 of the ramp averaged back: " + bg.ToString("0.0") + " dB (over 30)");
            Check(ba > 30, "x2 with alpha averaged back: " + ba.ToString("0.0") + " dB (over 30)");
            {   // seamless: the made texture's opposite edges match like its inner texels
                string f = Directory.GetFiles(p2, HT + "_*.dds")[0];
                int W, H, fmt, mips; var lv = DdsLevels(f, out W, out H, out fmt, out mips);
                var top = DdsLevel(f, lv[0], fmt);
                Check(Kind.Tiles(top, W, H, true) && Kind.Tiles(top, W, H, false), "x2 of the tiling texture still tiles (no seam)");
            }
            {   // the fence keeps its holes in every level
                string f = Directory.GetFiles(p2, HC + "_*.dds")[0];
                int W, H, fmt, mips; var lv = DdsLevels(f, out W, out H, out fmt, out mips);
                double c0 = Cover(DdsLevel(f, lv[0], fmt)), worst = 0; var cs = new StringBuilder();
                for (int m = 0; m < lv.Count; m++) cs.Append(Cover(DdsLevel(f, lv[m], fmt)).ToString("0.00")).Append(m + 1 < lv.Count ? " " : "");
                Console.WriteLine("fence coverage by level: " + cs);
                for (int m = 1; m < lv.Count && lv[m][1] >= W / 4; m++) worst = Math.Max(worst, Math.Abs(Cover(DdsLevel(f, lv[m], fmt)) - c0));
                Check(fmt == Pic.BC1 && worst < 0.12, "the fence stays BC1 with its holes: coverage " + c0.ToString("0.00") + ", levels within " + worst.ToString("0.00"));
            }
            {   // normal map: unit length after the resize
                string f = Directory.GetFiles(p2, HN + "_*.dds")[0];
                int W, H, fmt, mips; var lv = DdsLevels(f, out W, out H, out fmt, out mips);
                var top = DdsLevel(f, lv[0], fmt); int ok = 0, n = 0;
                for (int i = 0; i < top.Length; i += 4) { double x = top[i] / 127.5 - 1, y = top[i + 1] / 127.5 - 1, z = top[i + 2] / 127.5 - 1; if (Math.Abs(Math.Sqrt(x * x + y * y + z * z) - 1) < 0.08) ok++; n++; }
                Check(ok >= n * 0.95, "x2 normal map: " + (100.0 * ok / n).ToString("0") + " % of texels unit length (within 0.08)");
            }
            // the same every time, and carrying on where it stopped
            var shas = Directory.GetFiles(p2).Where(f => !f.EndsWith("pack.txt")).ToDictionary(f => Path.GetFileName(f), f => Sha(f));
            string one = Directory.GetFiles(p2, HT + "_*.dds")[0];
            File.Delete(one);
            File.WriteAllText(one + ".tmp", "cut off");
            Check(PackMaker.Make(d, new Args(new[] { "make", "--gt5", gt5, "--scale", "2" }, 1)) == 0 && File.Exists(one) && !File.Exists(one + ".tmp"), "make again carries on: the missing texture is made, the cut-off file goes");
            Check(Directory.GetFiles(p2).Where(f => !f.EndsWith("pack.txt")).All(f => shas.ContainsKey(Path.GetFileName(f)) && shas[Path.GetFileName(f)] == Sha(f)), "every file is byte for byte the same the second time");
            Check(PackMaker.Make(d, new Args(new[] { "make", "--gt5", gt5, "--scale", "4" }, 1)) == 0, "make x4 ran");
            string p4 = Path.Combine(d.Replace, "HD pack x4");
            Check(Directory.GetFiles(p4, HT + "_1024x1024_hd.dds").Length == 1, "x4 of the 256x256 is 1024x1024");
            Check(!Directory.Exists(p2) && Directory.Exists(Path.Combine(d.Off, "HD pack x2")), "making x4 unticks x2 (moved to textures\\off)");
            Check(PackMaker.Make(d, new Args(new[] { "make", "--gt5", gt5, "--scale", "2", "--only", "standard" }, 1)) == 0, "x2 with standard cars only ran");
            string p2b = Path.Combine(d.Replace, "HD pack x2");
            Check(Directory.Exists(p2b) && Directory.GetFiles(p2b, HG + "*").Length == 1 && Directory.GetFiles(p2b, HT + "*").Length == 0 && Directory.GetFiles(p2b, HA + "*").Length == 0,
                  "standard cars only: the standard car's texture, not the premium car's, not the unknown one");
            Check(PackMaker.Estimate(d, new Args(new[] { "estimate", "--gt5", gt5 }, 1)) == 0, "estimate ran");

            // 4. liveries: a red square over the tiling texture at 2x
            string liv = Path.Combine(d.Liveries, "Test livery");
            Directory.CreateDirectory(liv);
            File.WriteAllText(Path.Combine(liv, "livery.json"), "{\"name\": \"Test livery\", \"author\": \"selftest\"}");
            var over = Make(512, 512, delegate (int x, int y, byte[] o, int i) { bool on = x >= 100 && x < 200 && y >= 100 && y < 200; o[i] = 255; o[i + 3] = on ? (byte)255 : (byte)0; });
            Pic.SavePng(Path.Combine(liv, HT + "_sticker.png"), over, 512, 512);
            Check(Liveries.Make(d, new Args(new[] { "livery-make", "--gt5", gt5 }, 1)) == 0, "livery-make ran");
            string lp = Path.Combine(d.Replace, Liveries.PackName);
            var lf = Directory.GetFiles(lp, HT + "_*.dds");
            Check(lf.Length == 1, "the livery's texture is made");
            if (lf.Length == 1)
            {
                int W, H, fmt, mips; var lv = DdsLevels(lf[0], out W, out H, out fmt, out mips);
                var top = DdsLevel(lf[0], lv[0], fmt);
                int i0 = (150 * W + 150) * 4, i1 = (300 * W + 300) * 4;
                Check(W == 512 && top[i0] > 220 && top[i0 + 1] < 40 && Math.Abs(top[i1] - tile[((300 / 2) * 256 + 300 / 2) * 4]) < 40, "red where the sticker is, the game's texture elsewhere");
            }
            Check(Directory.GetFiles(Path.Combine(d.Replace, "HD pack x2")).All(f => !Path.GetFileName(f).StartsWith(HT)), "the HD pack leaves that texture to the livery");
            string zip = Path.Combine(root, "share.zip");
            Check(Liveries.Zip(d, new Args(new[] { "livery-zip", "--gt5", gt5, "--name", "Test livery", "--out", zip }, 1)) == 0, "livery-zip ran");
            using (var z = ZipFile.OpenRead(zip))
                Check(z.Entries.Count == 2 && z.Entries.Any(e => e.Name == "livery.json") && z.Entries.Any(e => e.Name.StartsWith(HT)), "the zip holds only livery.json and the sticker picture");
            Directory.Delete(liv, true);
            Check(Liveries.Install(d, new Args(new[] { "livery-install", zip, "--gt5", gt5 }, 1)) == 0 && File.Exists(Path.Combine(liv, HT + "_sticker.png")), "livery-install puts it back and makes it");
            {   // [hunt] a texel-read texture: a livery picture of another size is refused (the game would never show it)
                string rl = Path.Combine(d.Liveries, "Rect livery");
                Directory.CreateDirectory(rl);
                var red = Make(128, 64, delegate (int x, int y, byte[] o, int i) { o[i] = 255; o[i + 3] = 255; });
                Pic.SavePng(Path.Combine(rl, HR + "_big.png"), red, 128, 64);
                Liveries.Make(d, new Args(new[] { "livery-make", "--gt5", gt5 }, 1));
                bool refused = Directory.GetFiles(lp, HR + "*").Length == 0;
                File.Delete(Path.Combine(rl, HR + "_big.png"));
                Pic.SavePng(Path.Combine(rl, HR + "_own.png"), Make(64, 32, delegate (int x, int y, byte[] o, int i) { o[i] = 255; o[i + 3] = 255; }), 64, 32);
                Liveries.Make(d, new Args(new[] { "livery-make", "--gt5", gt5 }, 1));
                bool own = Directory.GetFiles(lp, HR + "*").Length == 1;
                Directory.Delete(rl, true);
                Liveries.Make(d, new Args(new[] { "livery-make", "--gt5", gt5 }, 1));
                Check(refused && own && Directory.GetFiles(lp, HR + "*").Length == 0, "a texel-read texture's livery: 2x refused, its own size made");
            }

            // 5. a theme pack
            string tz = Path.Combine(root, "theme.zip");
            using (var z = ZipFile.Open(tz, ZipArchiveMode.Create))
            {
                Action<string, byte[]> add = delegate (string n, byte[] data) { var e = z.CreateEntry(n); using (var s = e.Open()) s.Write(data, 0, data.Length); };
                add("My Theme/theme.json", Encoding.UTF8.GetBytes("{\"name\": \"Blue Menus\", \"author\": \"selftest\", \"description\": \"test\"}"));
                add("My Theme/textures/" + HU + "_menu.png", File.ReadAllBytes(Directory.GetFiles(dump, HU + "*")[0]));
                add("My Theme/music/menu/song.mp3", new byte[] { 1, 2, 3 });
                add("My Theme/music/race/a/b.mp3", new byte[] { 1 });   // a folder below a situation: left out
                add("My Theme/liveries/Stickers/" + HG + "_x.png", File.ReadAllBytes(Path.Combine(liv, HT + "_sticker.png")));
                add("My Theme/../evil.png", new byte[] { 1 });
            }
            string x2 = Path.Combine(d.Replace, "HD pack x2");
            Check(PackMaker.Make(d, new Args(new[] { "make", "--gt5", gt5, "--scale", "2" }, 1)) == 0 && Directory.GetFiles(x2, HU + "*").Length == 1,
                  "before the theme, the HD pack (all textures) has its own copy of the menu texture");
            string mineLiv = Path.Combine(d.Liveries, "Blue Menus - mine");   // [hunt] the player's own, named like the theme's
            Directory.CreateDirectory(mineLiv); File.WriteAllText(Path.Combine(mineLiv, "notes.txt"), "mine");
            Check(Themes.Install(d, new Args(new[] { "theme-install", tz, "--gt5", gt5 }, 1)) == 0, "theme-install ran");
            Check(File.Exists(Path.Combine(d.Replace, "Theme - Blue Menus", HU + "_menu.png")), "its picture is a pack of its own");
            Check(Directory.GetFiles(x2, HU + "*").Length == 0 && File.ReadAllLines(Path.Combine(x2, "pack.txt")).Contains("theme " + HU),
                  "installing it takes that texture out of the HD pack (no two files for one texture)");
            Check(File.Exists(Path.Combine(d.Themes, "Blue Menus", "music", "menu", "song.mp3")) && !Directory.Exists(Path.Combine(d.Themes, "Blue Menus", "music", "race")), "its menu music is there, nothing from a deeper folder");
            Check(Directory.Exists(Path.Combine(d.Liveries, "Blue Menus - Stickers")), "its livery is installed");
            Check(PackMaker.Make(d, new Args(new[] { "make", "--gt5", gt5, "--scale", "2" }, 1)) == 0 && Directory.GetFiles(Path.Combine(d.Replace, "HD pack x2"), HU + "*").Length == 0,
                  "the HD pack leaves a texture another ticked pack (the theme's) has a picture for");
            Check(!File.Exists(Path.Combine(root, "evil.png")) && !File.Exists(Path.Combine(gt5, "evil.png")), "nothing is written outside its folders");
            Check(Themes.Remove(d, new Args(new[] { "theme-remove", "--gt5", gt5, "--name", "Blue Menus" }, 1)) == 0 && !Directory.Exists(Path.Combine(d.Themes, "Blue Menus")) &&
                  !Directory.Exists(Path.Combine(d.Replace, "Theme - Blue Menus")) && !Directory.Exists(Path.Combine(d.Liveries, "Blue Menus - Stickers")), "theme-remove takes all of it out");
            Check(File.Exists(Path.Combine(mineLiv, "notes.txt")), "[hunt] theme-remove leaves the player's own livery named \"Blue Menus - mine\"");
            {   // [hunt] a theme installed by v0.1.248 (installed.txt without the list): its "<name> - *" folders go, as then
                Check(Themes.Install(d, new Args(new[] { "theme-install", tz, "--gt5", gt5 }, 1)) == 0, "theme-install again ran");
                string inst = Path.Combine(d.Themes, "Blue Menus", "installed.txt");
                File.WriteAllLines(inst, File.ReadAllLines(inst).Where(l => l != "liveries listed" && !l.StartsWith("livery ")).ToArray());
                Check(Themes.Remove(d, new Args(new[] { "theme-remove", "--gt5", gt5, "--name", "Blue Menus" }, 1)) == 0 && !Directory.Exists(Path.Combine(d.Liveries, "Blue Menus - Stickers")),
                      "[hunt] a theme from before the list: its livery still goes");
                if (Directory.Exists(mineLiv)) Directory.Delete(mineLiv, true);
            }
            Check(PackMaker.Make(d, new Args(new[] { "make", "--gt5", gt5, "--scale", "2" }, 1)) == 0 && Directory.GetFiles(x2, HU + "*").Length == 1,
                  "with the theme gone, making the HD pack again brings its own copy back");

            // 6. remove refuses folders it didn't make
            string foreign = Path.Combine(d.Replace, "Someone's pack");
            Directory.CreateDirectory(foreign); File.WriteAllText(Path.Combine(foreign, "x.png"), "x");
            PackMaker.Remove(d, new Args(new[] { "remove", "--gt5", gt5, "--pack", "Someone's pack" }, 1));
            Check(Directory.Exists(foreign), "remove leaves a pack it didn't make");
            Check(PackMaker.Remove(d, new Args(new[] { "remove", "--gt5", gt5, "--pack", "HD pack x4" }, 1)) == 0 && !Directory.Exists(p4), "remove takes out its own pack");

            // 7. [hunt] a pack.txt (a text file, maybe from someone else) naming files outside its own pack
            {
                string victim = Path.Combine(gt5, "victim.txt"), victim2 = Path.Combine(root, "victim2.txt");
                File.WriteAllText(victim, "keep me"); File.WriteAllText(victim2, "keep me");
                string shared = Path.Combine(d.Replace, "Shared HD");
                Directory.CreateDirectory(shared);
                File.WriteAllText(Path.Combine(shared, "pack.txt"), "settings scale 2 only all upscaler builtin max 1 tool GT5TexPack 0\r\n" +
                                  "done " + HU + " ..\\..\\..\\victim.txt\r\ndone " + HT + " " + victim2 + "\r\n");
                PackMaker.LeaveTo(d, new[] { HU, HT }, "theme");
                Check(File.Exists(victim) && File.Exists(victim2), "a pack.txt naming a file outside its pack (..\\ or a whole path) deletes nothing there");
                File.WriteAllText(Path.Combine(shared, "pack.txt"), "settings scale 2 only all upscaler builtin max 1 tool GT5TexPack 0\r\n" +
                                  "done " + HU + " ..\\..\\..\\victim.txt\r\ndone " + HT + " " + victim2 + "\r\n");
                PackMaker.Make(d, new Args(new[] { "make", "--gt5", gt5, "--scale", "2", "--pack", "Shared HD" }, 1));
                Check(File.Exists(victim) && File.Exists(victim2), "making that pack again with other settings deletes nothing outside it either");
                Check(PackMaker.OwnFile(shared, HT + "_512x512_hd.dds") != null && PackMaker.OwnFile(shared, "..\\" + HT + "_1x1_hd.dds") == null &&
                      PackMaker.OwnFile(shared, victim2) == null && PackMaker.OwnFile(shared, "") == null, "pack.txt names: only files of the tool's own kind");
                Directory.Delete(shared, true);
            }

            // 8. [hunt] zips from someone else: a file that unpacks to more than the zip says (a "zip bomb"), a device name,
            // a theme.json too big to be one
            {
                Func<string, Dictionary<string, byte[]>, string> mkzip = delegate (string file, Dictionary<string, byte[]> files)
                {
                    using (var z = ZipFile.Open(file, ZipArchiveMode.Create))
                        foreach (var kv in files) { var e = z.CreateEntry(kv.Key); using (var s = e.Open()) s.Write(kv.Value, 0, kv.Value.Length); }
                    return file;
                };
                var big = new byte[3 << 20];   // zeros: a few KB once deflated
                string bomb = mkzip(Path.Combine(root, "bomb.zip"), new Dictionary<string, byte[]> {
                    { "Bomb/theme.json", Encoding.UTF8.GetBytes("{\"name\": \"Bomb\"}") }, { "Bomb/music/menu/song.mp3", big } });
                var zb = File.ReadAllBytes(bomb);
                int madeUp = 0;
                for (int i = 0; i + 30 < zb.Length; i++)
                {   // the uncompressed size in the local header (offset 22) and the central directory (24): 1000
                    uint sig = BitConverter.ToUInt32(zb, i);
                    int at = sig == 0x04034b50 ? i + 22 : sig == 0x02014b50 ? i + 24 : -1;
                    if (at > 0 && BitConverter.ToUInt32(zb, at) == (uint)big.Length) { Array.Copy(BitConverter.GetBytes(1000u), 0, zb, at, 4); madeUp++; }
                }
                File.WriteAllBytes(bomb, zb);
                string why = "";
                try { Themes.Install(d, new Args(new[] { "theme-install", bomb, "--gt5", gt5 }, 1)); }
                catch (InvalidDataException e) { why = e.Message; }
                Check(madeUp == 2 && why != "", "a zip whose file unpacks to more than it says is refused: " + why);
                Check(!Directory.Exists(Path.Combine(d.Themes, "Bomb")) && !File.Exists(Path.Combine(d.Themes, "Bomb", "music", "menu", "song.mp3")), "and nothing of it stays");

                string dz = mkzip(Path.Combine(root, "Devices.zip"), new Dictionary<string, byte[]> {
                    { "livery/livery.json", Encoding.UTF8.GetBytes("{\"name\": \"Devices\"}") },
                    { "livery/CON.png", File.ReadAllBytes(Path.Combine(liv, HT + "_sticker.png")) },
                    { "livery/nul.txt", new byte[] { 1 } },
                    { "livery/" + HT + "_sticker.png", File.ReadAllBytes(Path.Combine(liv, HT + "_sticker.png")) } });
                Liveries.Install(d, new Args(new[] { "livery-install", dz, "--gt5", gt5 }, 1));
                string dl = Path.Combine(d.Liveries, "Devices");
                var got = Directory.Exists(dl) ? Directory.GetFiles(dl).Select(f => Path.GetFileName(f)).OrderBy(f => f).ToArray() : new string[0];
                Check(got.Length == 2 && got.Contains(HT + "_sticker.png") && got.Contains("livery.json"), "device names (CON.png, nul.txt) are left out of a livery: " + string.Join(", ", got));
                Check(Files.Device("con") && Files.Device("CON.png") && Files.Device("Com1.txt") && Files.Device("aux .md") && !Files.Device("console.png") && !Files.Device(HT + "_x.png"), "device names told apart");
                try { Directory.Delete(dl, true); } catch { }

                string hj = mkzip(Path.Combine(root, "hugejson.zip"), new Dictionary<string, byte[]> {
                    { "Huge/theme.json", Encoding.UTF8.GetBytes("{\"name\": \"Huge\", \"x\": \"" + new string('a', 2 << 20) + "\"}") } });
                why = "";
                try { Themes.Install(d, new Args(new[] { "theme-install", hj, "--gt5", gt5 }, 1)); }
                catch (InvalidDataException e) { why = e.Message; }
                Check(why != "" && !Directory.Exists(Path.Combine(d.Themes, "Huge")), "a theme.json over 1 MB is refused: " + why);
            }

            // 9. [hunt] pictures that lie: DDS files cut short, a PNG wider than asked for (refused from its header)
            {
                Func<int, int, int, byte[]> ddsHead = delegate (int w, int h, int extra)
                {   // a 32-bit DDS header (legacy, or DX10 when extra > 0) with no pixels after it
                    var b = new byte[128 + extra];
                    Array.Copy(BitConverter.GetBytes(0x20534444u), 0, b, 0, 4); Array.Copy(BitConverter.GetBytes(124u), 0, b, 4, 4);
                    Array.Copy(BitConverter.GetBytes((uint)h), 0, b, 12, 4); Array.Copy(BitConverter.GetBytes((uint)w), 0, b, 16, 4);
                    if (extra > 0) { Array.Copy(BitConverter.GetBytes(4u), 0, b, 80, 4); Array.Copy(BitConverter.GetBytes(0x30315844u), 0, b, 84, 4); if (b.Length >= 132) Array.Copy(BitConverter.GetBytes(28u), 0, b, 128, 4); }
                    else { Array.Copy(BitConverter.GetBytes(0x41u), 0, b, 80, 4); Array.Copy(BitConverter.GetBytes(32u), 0, b, 88, 4); Array.Copy(BitConverter.GetBytes(0xFFu), 0, b, 92, 4); }
                    return b;
                };
                Func<byte[], string> loadDds = delegate (byte[] b)
                {
                    int w, h, f;
                    try { Pic.LoadDds(b, out w, out h, out f); return "read"; }
                    catch (InvalidDataException e) { return e.Message; }
                    catch (Exception e) { return "crashed: " + e.GetType().Name; }
                };
                string r1 = loadDds(ddsHead(64, 64, 20)), r2 = loadDds(ddsHead(64, 64, 0)), r3 = loadDds(ddsHead(64, 64, 2));
                Check(r1 == "a cut-off DDS" && r2 == "a cut-off DDS" && r3 == "a cut-off DDS", "DDS files cut short are refused, not read past their end: " + r1 + " / " + r2 + " / " + r3);
                string wide = Path.Combine(root, "wide.png"), wider = Path.Combine(root, "wider.png");
                ZeroPng(wide, 9000, 16); ZeroPng(wider, 20000, 16);
                int pw, ph; string r4 = "read", r5 = "read", r6 = "";
                try { Pic.LoadPng(wide, out pw, out ph, 8192); } catch (InvalidDataException e) { r4 = e.Message; }
                try { Pic.LoadPng(wider, out pw, out ph); } catch (InvalidDataException e) { r5 = e.Message; }
                try { var px = Pic.LoadPng(wide, out pw, out ph); r6 = pw + "x" + ph + " " + px.Length; } catch (Exception e) { r6 = e.Message; }
                Check(r4.StartsWith("it is 9000x16") && r5.StartsWith("it is 20000x16") && r6 == "9000x16 " + (9000 * 16 * 4),
                      "a PNG wider than asked for is refused from its header; one within it is read: " + r4 + " / " + r5 + " / " + r6);
            }

            // 10. [hunt] liveries never bigger than the game's texture store (8192 a side)
            Check(Liveries.SizeProblem(256, 256, 2048, 2048) == null && Liveries.SizeProblem(1024, 512, 8192, 4096) == null &&
                  Liveries.SizeProblem(2048, 2048, 16384, 16384) != null && Liveries.SizeProblem(4096, 1024, 16384, 4096) != null &&
                  Liveries.SizeProblem(256, 256, 300, 300) != null && Liveries.SizeProblem(256, 256, 4096, 4096) != null,
                  "livery pictures: 1, 2, 4 or 8 times the texture and at most 8192 a side (" + Liveries.SizeProblem(2048, 2048, 16384, 16384) + ")");
            Check(Liveries.TemplateScale(4096, 4096, 4) == 2 && Liveries.TemplateScale(2048, 1024, 4) == 4 && Liveries.TemplateScale(8192, 64, 2) == 1 &&
                  Liveries.TemplateScale(256, 256, 4) == 4, "templates are made at most 8192 a side");

            // 11. [hunt] the drive fills up while a pack is made: it stops and says so, and carries on next time
            {
                string fp = Path.Combine(d.Replace, "Full test");
                Files.TestFree = PackMaker.KeepFree + 100000;   // room for a texture or two of these, not all
                int r = PackMaker.Make(d, new Args(new[] { "make", "--gt5", gt5, "--scale", "2", "--pack", "Full test" }, 1));
                int part = Directory.Exists(fp) ? Directory.GetFiles(fp, "*_hd.*").Length : -1;
                Files.TestFree = 0;
                int r0 = PackMaker.Make(d, new Args(new[] { "make", "--gt5", gt5, "--scale", "2", "--pack", "Full test" }, 1));
                Files.TestFree = -2;
                int r2 = PackMaker.Make(d, new Args(new[] { "make", "--gt5", gt5, "--scale", "2", "--pack", "Full test" }, 1));
                int all = Directory.Exists(fp) ? Directory.GetFiles(fp, "*_hd.*").Length : -1;
                Check(r == 1 && r0 == 1 && part >= 0 && r2 == 0 && all > part, "a full drive stops the pack (" + part + " made) with exit 1; with room it carries on to all " + all);
                try { Directory.Delete(fp, true); } catch { }
            }

            // 13. [hunt] the game running with textures being saved: it keeps owners.txt open for writing (fopen "ab")
            {
                string why = "";
                int r = -1;
                using (var held = new FileStream(Path.Combine(d.Dump, "owners.txt"), FileMode.Append, FileAccess.Write, FileShare.ReadWrite))
                {
                    try { r = PackMaker.Estimate(d, new Args(new[] { "estimate", "--gt5", gt5 }, 1)); }
                    catch (Exception e) { why = e.Message; }
                }
                Check(r == 0 && why == "", "owners.txt is read while the game has it open for writing" + (why != "" ? ": " + why : ""));
            }

            // 14. numbers stay numbers: PNGs value for value, tables left alone, a car's alpha, and a pack of the version before put right
            {
                var any = new byte[64 * 48 * 4]; new Random(7).NextBytes(any); for (int i = 0; i < any.Length; i += 4) if (i % 12 == 0) any[i + 3] = 0;
                string pf = Path.Combine(root, "any.png"); int pw, ph; Pic.SavePng(pf, any, 64, 48); var got = Pic.LoadPng(pf, out pw, out ph);
                Check(pw == 64 && ph == 48 && got.SequenceEqual(any), "a PNG is written and read without changing one value, also under an alpha of 0");

                string g2 = Path.Combine(root, "cars"), du = Path.Combine(g2, "textures", "dump"); Directory.CreateDirectory(du); var c = Dirs.From(new Args(new[] { "x", "--gt5", g2 }, 1));
                const string PT = "A000000000000001", BO = "A000000000000002", UN = "A000000000000003", RI = "A000000000000004", LG = "A000000000000005", HM = "A000000000000006", LV = "A000000000000007";
                var paint = Make(64, 4, delegate (int x, int y, byte[] o, int i) { o[i] = y == 1 ? C(30 + x) : (byte)255; o[i + 1] = y == 1 ? C(60 + x) : (byte)255; o[i + 2] = y == 1 ? C(150 + x) : (byte)255; });
                Pic.SavePng(Path.Combine(du, PT + "_64x4_a8r8g8b8.png"), paint, 64, 4);
                // A body: it mirrors a lot (230 to 254), less and less towards the gaps, black windows that mirror nothing (0).
                var body = Make(128, 128, delegate (int x, int y, byte[] o, int i)
                {
                    bool win = x >= 40 && x < 80 && y >= 40 && y < 72; int gap = Math.Min(Math.Abs(x - 20), Math.Abs(y - 100));
                    o[i] = o[i + 1] = o[i + 2] = win ? (byte)0 : (byte)(gap < 2 ? 40 : 200); o[i + 3] = win ? (byte)0 : gap < 3 ? (byte)(120 + 40 * gap) : (byte)(236 + (x + y) % 19);
                });
                foreach (var h in new[] { BO, UN, LV }) DumpDds(du, h, h == BO ? body : Make(128, 128, delegate (int x, int y, byte[] o, int i) { for (int k = 0; k < 4; k++) o[i + k] = body[i + k]; o[i] = h == UN ? (byte)(o[i] / 2) : (byte)(o[i] / 3); }), 128, 128, Pic.BC3);
                DumpDds(du, RI, tile, 256, 256, Pic.BC1); DumpDds(du, HM, alpha, 256, 128, Pic.BC3);
                var leaf = Make(128, 128, delegate (int x, int y, byte[] o, int i) { bool on = (x / 16 + y / 16) % 2 == 0; o[i] = o[i + 1] = o[i + 2] = o[i + 3] = on ? (byte)255 : (byte)0; });
                DumpDds(du, LG, leaf, 128, 128, Pic.BC3);
                File.WriteAllText(Path.Combine(du, "owners.txt"), "T " + PT + " 00770005 hq\nT " + BO + " 00770005 hq\nT " + LV + " 00770005 hq\nP 00770005\n");
                Func<string[], int> run = delegate (string[] a2) { var x = new Args(a2.Concat(new[] { "--gt5", g2, "--now" }).ToArray(), 1); return a2[0] == "mend" ? Mend.Run(c, x) : a2[0] == "livery-make" ? Liveries.Make(c, x) : PackMaker.Make(c, x); };
                Check(run(new[] { "make", "--scale", "2" }) == 0, "a pack with a car in it ran");
                string cp = Path.Combine(c.Replace, "HD pack x2"), cm = Path.Combine(cp, "pack.txt");
                Check(Directory.GetFiles(cp, PT + "*").Length == 0, "the table that colours the paint (64x4) is not made bigger");
                Func<string, byte[], string> judge = delegate (string h, byte[] src)
                {
                    var fs = Directory.GetFiles(cp, h + "_256x256_hd.dds"); if (fs.Length != 1) return "not there"; int W, H, f; var q = Pic.Load(fs[0], out W, out H, out f); var was = Bc.Decode(Bc.Encode(src, 128, 128, Pic.BC3), 0, 128, 128, Pic.BC3);
                    var dn = Down(q, W, H, 2); int worst = 0, none = 0; double sum = 0; for (int i = 3; i < dn.Length; i += 4) { int e = Math.Abs(dn[i] - was[i]); worst = Math.Max(worst, e); sum += e; } for (int i = 3; i < q.Length; i += 4) if (q[i] == 255) none++;
                    int win = (90 * W + 100) * 4, w2 = (130 * W + 140) * 4; return (none == 0 && sum / (dn.Length / 4) < 1.5 && q[win] + q[win + 3] == 0 && q[w2] + q[w2 + 3] == 0 ? "" : "WRONG ") + "off by " + (sum / (dn.Length / 4)).ToString("0.00") + " on average, " + worst + " at most, " + none + " texels that mirror nothing";
                };
                string j1 = judge(BO, body), j2 = Directory.GetFiles(cp, UN + "*").Length == 1 ? "there" : "WRONG";
                Check(!j1.Contains("WRONG") && j1 != "not there" && j2 == "there", "a car's alpha stays the number it is: " + j1);
                {
                    int W, H, f; var q = Pic.Load(Directory.GetFiles(cp, UN + "*")[0], out W, out H, out f); int none = 0; for (int i = 3; i < q.Length; i += 4) if (q[i] == 255) none++;
                    Check(none == 0, "also when nobody said it is a car's (" + none + " texels of 255)");
                }
                {   // a plain light grey, a bit of it darker, is no normal map
                    var grey = Make(64, 64, delegate (int x, int y, byte[] o, int i) { o[i] = o[i + 1] = o[i + 2] = (byte)(x > 60 && y > 60 ? 190 : 208); });
                    int f; var up = Up.Builtin(grey, 64, 64, 2, true, true, Kind.Normal(grey, 64, 64), 0, true, true); f = up[(40 * 128 + 40) * 4];
                    Check(Kind.Normal(grey, 64, 64, false) && !Kind.Normal(grey, 64, 64) && f == 208 && Mend.Wrong(grey, 64, 64, 1, false) != null, "a plain grey stays the grey it is (" + f + " of 208)");
                }
                {   // plain colours keep their value in DXT blocks
                    int worst = 0; var c4 = new byte[64 * 64 * 4];
                    for (int i = 0; i < 4096; i++) { int bl = i / 64 / 4 * 16 + i % 64 / 4; c4[i * 4] = (byte)(bl * 7 % 256); c4[i * 4 + 1] = (byte)(bl * 13 % 256); c4[i * 4 + 2] = (byte)(bl * 29 % 256); c4[i * 4 + 3] = 255; }
                    foreach (int kind in new[] { Pic.BC1, Pic.BC3 }) { var dc = Bc.Decode(Bc.Encode(c4, 64, 64, kind), 0, 64, 64, kind); for (int i = 0; i < dc.Length; i++) worst = Math.Max(worst, Math.Abs(dc[i] - c4[i])); }
                    Check(worst <= 2, "plain colours come within 2 of what they were (" + worst + ")");
                }
                foreach (string old in Mend.Old.Take(2))
                {
                    // The same pack as the version before would have left it: wrong files, a wrong livery, a hand-made picture beside them.
                    var right = Directory.GetFiles(cp, "*_hd.*").ToDictionary(x => Path.GetFileName(x), x => Sha(x)); var lines = File.ReadAllLines(cm).Select(l => l.Replace(PackMaker.Tool, old)).ToList();
                    Pic.SavePng(Path.Combine(cp, PT + "_128x8_hd.png"), new byte[128 * 8 * 4], 128, 8); lines.Add("done " + PT + " " + PT + "_128x8_hd.png");
                    string bf = Path.Combine(cp, BO + "_256x256_hd.dds"), rf = Path.Combine(cp, RI + "_512x512_hd.dds"), hf = Path.Combine(cp, HM + "_512x256_hd.dds"), uf = Path.Combine(cp, UN + "_256x256_hd.dds");
                    var then = new DateTime(2026, 11, 26, 12, 0, 0, DateTimeKind.Utc); Action<string, string> put = delegate (string x, string y) { File.WriteAllText(x, y); File.SetLastWriteTimeUtc(x, then); };
                    put(bf, "wrong"); put(uf, "wrong"); put(rf, "right"); put(hf, "right too"); File.SetLastWriteTimeUtc(Path.Combine(cp, PT + "_128x8_hd.png"), then); File.SetAttributes(uf, FileAttributes.ReadOnly);
                    File.SetLastWriteTimeUtc(Path.Combine(cp, LG + "_256x256_hd.dds"), then); File.WriteAllLines(cm, lines.ToArray()); File.SetLastWriteTimeUtc(cm, then);
                    string mine = Path.Combine(c.Replace, "By hand"), ml = Path.Combine(c.Liveries, "Mine"), lo = Path.Combine(c.Replace, Liveries.PackName); Directory.CreateDirectory(mine); Directory.CreateDirectory(ml); Directory.CreateDirectory(lo);
                    File.WriteAllText(Path.Combine(mine, PT + "_mine.png"), "by hand"); Pic.SavePng(Path.Combine(ml, LV + "_128x128.png"), Make(256, 256, delegate (int x, int y, byte[] o, int i) { o[i] = 255; o[i + 3] = x > 200 && y > 200 ? (byte)255 : (byte)0; }), 256, 256);
                    run(new[] { "livery-make" }); string lf2 = Directory.GetFiles(lo, LV + "*")[0], lsha = Sha(lf2), lpic = Sha(Path.Combine(ml, LV + "_128x128.png")); put(lf2, "wrong"); File.WriteAllText(Path.Combine(lo, "pack.txt"), File.ReadAllText(Path.Combine(lo, "pack.txt")).Replace(PackMaker.Tool, old));
                    File.WriteAllLines(cm, lines.Where(l => !l.Contains(LV)).ToArray()); File.SetLastWriteTimeUtc(cm, then); File.SetAttributes(cm, FileAttributes.ReadOnly);
                    Check(run(new[] { "mend" }) == 0, "a pack of " + old + " is put right");
                    Check(!File.Exists(Path.Combine(cp, PT + "_128x8_hd.png")) && File.ReadAllLines(cm).Contains("table " + PT), "its table is taken out, and said to be one");
                    Check(Sha(bf) == right[Path.GetFileName(bf)] && Sha(uf) == right[Path.GetFileName(uf)], "what mirrored wrong is made again (one was read-only, and so was pack.txt)");
                    Check(File.ReadAllText(rf) == "right" && File.ReadAllText(hf) == "right too", "what was right isn't touched");
                    Check(File.ReadAllText(Path.Combine(mine, PT + "_mine.png")) == "by hand" && Sha(Path.Combine(ml, LV + "_128x128.png")) == lpic && Sha(lf2) == lsha, "a hand-made picture and a livery's own stay; the livery is laid over the right texture");
                    Check(File.ReadAllLines(cm).Count(l => l.StartsWith("again ")) == 0 && File.ReadAllText(cm).Contains(PackMaker.Tool) && File.GetLastWriteTimeUtc(cm) == then, "pack.txt says so, with its own time");
                    Check(run(new[] { "mend" }) == 2, "and there is nothing to do the next time");
                    // Ended in the middle: looked through, one made, one not.
                    File.Delete(bf); File.WriteAllLines(cm, File.ReadAllLines(cm).Where(l => !l.Contains(BO)).Concat(new[] { "again " + BO }).ToArray()); File.SetLastWriteTimeUtc(cm, then);
                    Check(run(new[] { "mend" }) == 0 && Sha(bf) == right[Path.GetFileName(bf)] && File.ReadAllText(rf) == "right" && File.GetLastWriteTimeUtc(cm) == then && File.GetLastWriteTimeUtc(bf) == then, "ended in the middle it carries on, and pack.txt keeps its time");
                    // "Make" on such a pack makes only the wrong ones again, too; an unticked one waits.
                    put(bf, "wrong"); File.WriteAllLines(cm, File.ReadAllLines(cm).Select(l => l.Replace(PackMaker.Tool, old)).ToArray());
                    Directory.CreateDirectory(c.Off); Directory.Move(cp, Path.Combine(c.Off, "HD pack x2")); Check(run(new[] { "mend" }) == 2, "an unticked pack is left for later"); Directory.Move(Path.Combine(c.Off, "HD pack x2"), cp);
                    Check(run(new[] { "make", "--scale", "2" }) == 0 && Sha(bf) == right[Path.GetFileName(bf)] && File.ReadAllText(rf) == "right" && File.ReadAllText(hf) == "right too", "making it again does the same, and nothing else twice");
                    // Looked through in part (one is known to be right), and a picture the player painted over: his, for good.
                    put(bf, "wrong"); put(uf, "his own"); File.SetLastWriteTimeUtc(uf, then.AddHours(1)); File.WriteAllLines(cm, File.ReadAllLines(cm).Select(l => l.Replace(PackMaker.Tool, old)).ToArray()); File.SetLastWriteTimeUtc(cm, then); File.WriteAllText(cm + ".seen4", BO + "\r\n");
                    Check(run(new[] { "mend" }) == 0 && File.ReadAllText(bf) == "wrong" && !File.Exists(cm + ".seen4"), "a look that was ended goes on where it was");
                    Check(File.ReadAllText(uf) == "his own" && File.ReadAllLines(cm).Contains("mine " + UN + " " + Path.GetFileName(uf)) && run(new[] { "make", "--scale", "2" }) == 0 && run(new[] { "make", "--scale", "2", "--only", "world" }) == 0 && File.ReadAllText(uf) == "his own", "a picture the player changed stays his, also when the pack is made again");
                    File.Delete(uf); File.Delete(bf); File.WriteAllLines(cm, File.ReadAllLines(cm).Where(l => !l.Contains(BO)).ToArray()); Check(run(new[] { "make", "--scale", "2" }) == 0 && Sha(uf) == right[Path.GetFileName(uf)] && Sha(bf) == right[Path.GetFileName(bf)], "until he takes it out");
                }
                // A name nobody knows, or none: left alone, and not a reason to look.
                foreach (string odd in new[] { "settings scale 2 only all upscaler builtin max 4096 tool GT5TexPack 0", "settings scale 2 only all upscaler builtin max 4096", "# nothing said" })
                {
                    string p = Path.Combine(cp, BO + "_256x256_hd.dds"), t = odd + "\r\ndone " + BO + " " + Path.GetFileName(p) + "\r\nagain " + UN + "\r\n"; File.WriteAllText(p, "theirs"); File.WriteAllText(cm, t);
                    Check(run(new[] { "mend" }) == 2 && File.ReadAllText(p) == "theirs" && File.ReadAllText(cm) == t, "a pack of " + (odd.Contains("tool") ? "an unknown version" : "no version") + " is left alone");
                }
            }

            // 15. a rail, nearly solid, that the game asks for 239 of 255, and the table that says where the sun falls: right in a new pack, put right in an old one
            {
                string g3 = Path.Combine(root, "track"), du = Path.Combine(g3, "textures", "dump"); Directory.CreateDirectory(du); var c = Dirs.From(new Args(new[] { "x", "--gt5", g3 }, 1));
                const string LG = "B000000000000007", RL = "B000000000000001", FE = "B000000000000002", LT = "B000000000000003", DK = "B000000000000004", HI = "B000000000000005", L3 = "B000000000000006";
                var rail = Make(256, 128, delegate (int x, int y, byte[] o, int i) { bool on = y >= 20 && (x % 64 > 5 || y < 100); o[i] = o[i + 1] = o[i + 2] = on ? (byte)(150 + x % 32) : (byte)0; o[i + 3] = on ? (byte)247 : (byte)0; });
                Func<bool, byte[]> sun = delegate (bool corner) { return Make(256, 256, delegate (int x, int y, byte[] o, int i) { bool on = y < 8 ? corner && x >= 248 : y < 248 && (x / 23 + y / 31) % 3 == 0; o[i] = o[i + 1] = o[i + 2] = on ? (byte)255 : (byte)0; o[i + 3] = 255; }); };
                DumpDds(du, RL, rail, 256, 128, Pic.BC3); DumpDds(du, HI, rail, 256, 128, Pic.BC3); DumpDds(du, FE, fence, 128, 128, Pic.BC1); DumpDds(du, LT, sun(true), 256, 256, Pic.BC1); DumpDds(du, L3, sun(true), 256, 256, Pic.BC3); DumpDds(du, DK, sun(false), 256, 256, Pic.BC1);
                Check(Kind.Light(sun(true), 256, 256) && !Kind.Light(sun(false), 256, 256) && !Kind.Light(tile, 256, 256) && !Kind.Light(fence, 128, 128), "a track's light table is known by its corner");
                Func<string[], int> run = delegate (string[] a2) { var x = new Args(a2.Concat(new[] { "--gt5", g3, "--now" }).ToArray(), 1); return a2[0] == "mend" ? Mend.Run(c, x) : a2[0] == "livery-make" ? Liveries.Make(c, x) : PackMaker.Make(c, x); };
                Check(run(new[] { "make", "--scale", "2" }) == 0, "a pack of a track ran");
                string cp = Path.Combine(c.Replace, "HD pack x2"), cm = Path.Combine(cp, "pack.txt"), rl = Path.Combine(cp, RL + "_512x256_hd.dds"), hi = Path.Combine(cp, HI + "_512x256_hd.dds"), fe = Path.Combine(cp, FE + "_256x256_hd.dds"), dk = Path.Combine(cp, DK + "_512x512_hd.dds"), lt = Path.Combine(cp, LT + "_512x512_hd.dds");
                Func<bool> none = delegate { return Directory.GetFiles(cp, LT + "*").Length + Directory.GetFiles(cp, L3 + "*").Length == 0 && File.ReadAllLines(cm).Count(l => l == "table " + LT || l == "table " + L3) == 2; };
                Check(none() && File.Exists(dk), "light tables are left to the game, a dark picture isn't"); DateTime made = File.GetLastWriteTimeUtc(dk);
                Check(run(new[] { "make", "--scale", "2" }) == 0 && none() && File.GetLastWriteTimeUtc(dk) == made, "also when it is made again");
                // How much of each level is there at the value the game asks for.
                Func<string, int, string> far = delegate (string f, int ask)
                {
                    int W, H, fmt, mips; var lv = DdsLevels(f, out W, out H, out fmt, out mips); var t = new StringBuilder();
                    for (int m = 0; m < lv.Count && lv[m][1] >= 16 && lv[m][2] >= 16; m++) { var q = DdsLevel(f, lv[m], fmt); int on = 0; for (int i = 3; i < q.Length; i += 4) if (q[i] > ask) on++; t.Append((400 * on / q.Length).ToString()).Append(' '); }
                    return t.ToString().Trim();
                };
                string r1 = far(rl, 239), f1 = far(fe, 128); var part = r1.Split(' ').Select(int.Parse).ToArray();
                Check(part.Length == 5 && part.All(v => v > 60 && v <= part[0] + 3), "a rail stays solid in every level (percent there: " + r1 + ")");
                var fp = f1.Split(' ').Select(int.Parse).ToArray(); Check(fp.Take(3).All(v => Math.Abs(v - fp[0]) < 6) && fp.All(v => v > fp[0] - 6 && v < fp[0] + 35), "a fence doesn't thin out, and gets denser only where it is a few texels across, as the game's own do (" + f1 + ")");
                // As the versions before left it: every level below the top at half the alpha, or thinned out.
                var then = new DateTime(2026, 12, 30, 12, 0, 0, DateTimeKind.Utc);
                Action<string> spoil = delegate (string f)
                {
                    int W, H, fmt, mips; var lv = DdsLevels(f, out W, out H, out fmt, out mips); var b = File.ReadAllBytes(f);
                    for (int m = 1; m < lv.Count; m++) { var q = DdsLevel(f, lv[m], fmt); for (int i = 3; i < q.Length; i += 4) q[i] = fmt == Pic.BC1 ? (byte)(i / 4 % 3 == 0 ? q[i] : 0) : (byte)(q[i] * 130 / 255); var e = Bc.Encode(q, lv[m][1], lv[m][2], fmt); Buffer.BlockCopy(e, 0, b, lv[m][0], e.Length); }
                    File.SetAttributes(f, FileAttributes.Normal); File.WriteAllBytes(f, b); File.SetLastWriteTimeUtc(f, then);
                };
                Func<string, string> top = delegate (string f) { int W, H, fmt, mips; var lv = DdsLevels(f, out W, out H, out fmt, out mips); return Sha2(File.ReadAllBytes(f).Skip(lv[0][0]).Take(lv[0][3]).ToArray()); };
                string dsha = Sha(dk), rtop = top(rl), ftop = top(fe);
                foreach (string old in Mend.Old)
                {
                    spoil(rl); spoil(fe); spoil(hi); string spoilt = Sha(hi); File.SetLastWriteTimeUtc(hi, then.AddHours(1)); File.WriteAllText(lt, "made bigger"); File.SetLastWriteTimeUtc(lt, then); File.SetLastWriteTimeUtc(dk, then); File.SetAttributes(rl, FileAttributes.ReadOnly);
                    var lines = File.ReadAllLines(cm).Where(l => !l.Contains(LT) && !l.StartsWith("mine ") && !l.Contains(HI)).Select(l => l.Replace(PackMaker.Tool, old)).Concat(new[] { "done " + HI + " " + Path.GetFileName(hi), "done " + LT + " " + Path.GetFileName(lt) }).ToArray();
                    File.WriteAllLines(cm, lines); File.SetLastWriteTimeUtc(cm, then); File.WriteAllText(cm + ".seen", RL + "\r\n" + LT + "\r\n");
                    string fd = Directory.GetFiles(du, FE + "*")[0]; File.Move(fd, fd + ".away");                        // its saved texture is gone
                    string lg; double len; { var q = Up.Builtin(sun(true), 256, 256, 2, true, true, false, 0, true, true); lg = Path.Combine(cp, PackMaker.Write(LG, 1, q, 512, 512, false, cp, "hd", out len)); } File.SetLastWriteTimeUtc(lg, then); File.AppendAllText(cm, "done " + LG + " " + Path.GetFileName(lg) + "\r\n"); File.SetLastWriteTimeUtc(cm, then);
                    Check(far(rl, 239) != r1 && run(new[] { "mend" }) == 0, "a track's pack of " + old + " is put right");
                    File.Move(fd + ".away", fd);
                    Check(far(rl, 239) == r1 && top(rl) == rtop, "the rail is there again from far away, and up close nothing changed (" + far(rl, 239) + ")");
                    Check(far(fe, 128) == f1 && top(fe) == ftop, "so is a fence whose saved texture is gone (" + far(fe, 128) + ")");
                    Check(none() && !File.Exists(lg) && File.ReadAllLines(cm).Contains("table " + LG), "the light table is out of it, and one whose saved texture is gone"); Check(Sha(dk) == dsha, "what was right isn't touched"); Check(Sha(hi) == spoilt && File.ReadAllLines(cm).Contains("mine " + HI + " " + Path.GetFileName(hi)), "a picture the player changed stays his");
                    Check(File.ReadAllLines(cm).Count(l => l.StartsWith("settings ") && l.EndsWith(PackMaker.Tool)) == 1 && !File.Exists(cm + ".seen") && !File.Exists(cm + ".seen4") && File.GetLastWriteTimeUtc(cm) == then && File.GetLastWriteTimeUtc(rl) == then && run(new[] { "mend" }) == 2, "it is written down, once and for all");
                    // Ended in the middle of a file: its levels are half old and half new, and pack.txt still names the version before.
                    spoil(fe); var half = File.ReadAllBytes(rl); spoil(rl); var bad = File.ReadAllBytes(rl); Buffer.BlockCopy(half, 0, bad, 0, half.Length * 9 / 10); File.WriteAllBytes(rl, bad); File.SetLastWriteTimeUtc(rl, then);
                    File.WriteAllLines(cm, File.ReadAllLines(cm).Select(l => l.Replace(PackMaker.Tool, old)).ToArray()); File.SetLastWriteTimeUtc(cm, then); File.WriteAllText(cm + ".seen4", DK + "\r\n");
                    Check(run(new[] { "mend" }) == 0 && far(rl, 239) == r1 && far(fe, 128) == f1 && !File.Exists(cm + ".seen4"), "ended in the middle, the next look goes on");
                }
                // A livery over a rail.
                string ml = Path.Combine(c.Liveries, "Red rail"), lo = Path.Combine(c.Replace, Liveries.PackName); Directory.CreateDirectory(ml);
                Pic.SavePng(Path.Combine(ml, RL + "_mine.png"), Make(256, 128, delegate (int x, int y, byte[] o, int i) { o[i] = 255; o[i + 3] = x > 200 && y > 40 && y < 80 ? (byte)255 : (byte)0; }), 256, 128); run(new[] { "livery-make" });
                string ll = Directory.GetFiles(lo, RL + "*.dds")[0], lf3 = far(ll, 239), lm = Path.Combine(lo, "pack.txt"), lt1 = top(ll); spoil(ll); File.WriteAllText(lm, File.ReadAllText(lm).Replace(PackMaker.Tool, "GT5TexPack 3")); File.SetLastWriteTimeUtc(lm, then);
                Check(far(ll, 239) != lf3 && run(new[] { "mend" }) == 0 && far(ll, 239) == lf3 && top(ll) == lt1 && File.ReadAllText(lm).Contains(PackMaker.Tool), "and so is a livery's rail (" + lf3 + ")");
            }

            // 12. [hunt] names from other people's theme.json / livery.json: always a folder of its own, never the one above
            {
                string top = Path.Combine(root, "names");
                Directory.CreateDirectory(top);
                var bad = new List<string>();
                foreach (string x in new[] { ". .", " . ", ". . .", "..", "...", "a .", "a. .", "CON", "nul.png", "Com1", "a/../b", "..\\x",
                                             new string('a', 59) + " b", new string('b', 59) + ".c", "Blue Menus" })
                {
                    string c = Files.Clean(x);
                    if (c == "") continue;   // the callers use a name of their own then
                    string full;
                    try { full = Path.GetFullPath(Path.Combine(top, c)); }
                    catch (Exception e) { bad.Add("\"" + x + "\" -> \"" + c + "\" (" + e.Message + ")"); continue; }
                    if (!string.Equals(Path.GetDirectoryName(full), top, StringComparison.OrdinalIgnoreCase) || Path.GetFileName(full) != c || Files.Device(c))
                        bad.Add("\"" + x + "\" -> \"" + c + "\"");
                }
                Check(bad.Count == 0 && Files.Clean("Blue Menus") == "Blue Menus", "a cleaned name is always a folder of its own: " + (bad.Count == 0 ? "yes" : string.Join(", ", bad)));
            }

            Console.WriteLine((fails == 0 ? "ALL PASSED" : fails + " FAILED") + " in " + sw.Elapsed.TotalSeconds.ToString("0.0") + " s; files in " + root);
            if (!a.Has("keep")) { try { Directory.Delete(root, true); } catch { } }
            return fails == 0 ? 0 : 1;
        }
        static string Sha2(byte[] b) { using (var s = System.Security.Cryptography.SHA256.Create()) return BitConverter.ToString(s.ComputeHash(b)); }
        // [hunt] A PNG of w x h black RGBA texels written straight (rows of zeros deflate to almost nothing).
        static void ZeroPng(string path, int w, int h)
        {
            Func<byte[], uint> crc = delegate (byte[] data)
            {
                uint c = 0xFFFFFFFFu;
                foreach (byte x in data) { c ^= x; for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1; }
                return ~c;
            };
            Func<uint, byte[]> be = delegate (uint v) { return new[] { (byte)(v >> 24), (byte)(v >> 16), (byte)(v >> 8), (byte)v }; };
            var ms = new MemoryStream();
            Action<string, byte[]> chunk = delegate (string type, byte[] data)
            {
                var td = Encoding.ASCII.GetBytes(type).Concat(data).ToArray();
                ms.Write(be((uint)data.Length), 0, 4); ms.Write(td, 0, td.Length); ms.Write(be(crc(td)), 0, 4);
            };
            ms.Write(new byte[] { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A }, 0, 8);
            chunk("IHDR", be((uint)w).Concat(be((uint)h)).Concat(new byte[] { 8, 6, 0, 0, 0 }).ToArray());
            var z = new MemoryStream();
            z.WriteByte(0x78); z.WriteByte(0x01);
            long n = (long)h * (1 + (long)w * 4);
            using (var df = new DeflateStream(z, CompressionMode.Compress, true))
            {
                var row = new byte[1 + w * 4];
                for (int y = 0; y < h; y++) df.Write(row, 0, row.Length);
            }
            z.Write(be((uint)((n % 65521) << 16 | 1)), 0, 4);   // Adler-32 of n zeros: a = 1, b = n
            chunk("IDAT", z.ToArray());
            chunk("IEND", new byte[0]);
            File.WriteAllBytes(path, ms.ToArray());
        }
        static double Cover(byte[] p) { long c = 0, n = p.Length / 4; for (long i = 0; i < n; i++) if (p[i * 4 + 3] >= 128) c++; return (double)c / n; }
    }
}
