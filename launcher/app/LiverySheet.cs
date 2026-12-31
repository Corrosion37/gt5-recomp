// What the livery editor (LiveryEditor.cs) works with: the car's own textures as the game saved them (GT5\textures\dump), the pieces that lie on
// one, how each is drawn, and the files of a livery. Nothing of the game's goes into those: the sheet is only looked at.
//   GT5\liveries\<name>\<hash>_<w>x<h>.png    the pieces alone, clear everywhere else; GT5TexPack livery-make lays it over the game's
//   GT5\liveries\<name>\layers\<hash>.json    the pieces, to go on with later, and the player's pictures beside it (neither is shared)
using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    // One texture the game saved.
    class CarSheet
    {
        public string Hash, File1, Car = "", Part = ""; public int W, H; public DateTime Time; public bool Dds;
        static readonly Regex Name = new Regex(@"^([0-9A-Fa-f]{16})_(\d+)x(\d+)_([A-Za-z0-9]+)\.(dds|png)$", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);     // (no _rect: the game reads those point by point)

        public static CarSheet Of(string file)
        {
            var m = Name.Match(Path.GetFileName(file)); int w, h;
            if (!m.Success || !int.TryParse(m.Groups[2].Value, out w) || !int.TryParse(m.Groups[3].Value, out h) || w < 32 || h < 32 || w > 8192 || h > 8192) return null;
            return new CarSheet { Hash = m.Groups[1].Value.ToUpperInvariant(), W = w, H = h, File1 = file, Dds = m.Groups[5].Value.Equals("dds", StringComparison.OrdinalIgnoreCase) };
        }
        // Every saved texture, with the car it was seen on (owners.txt: "T <hash> <car> <part>").
        public static List<CarSheet> All(string gt5)
        {
            var l = new List<CarSheet>(); string dump = Path.Combine(gt5, "textures", "dump");
            try
            {
                if (!Directory.Exists(dump)) return l;
                var car = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase); var part = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase); string own = Path.Combine(dump, "owners.txt");
                if (File.Exists(own))
                    using (var fs = new FileStream(own, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) using (var r = new StreamReader(fs))
                    { string x; while ((x = r.ReadLine()) != null) { var t = x.Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries); if (t.Length >= 3 && t[0] == "T") { car[t[1]] = t[2]; if (t.Length > 3) part[t[1]] = t[3]; } } }
                foreach (var f in new DirectoryInfo(dump).GetFiles())
                {
                    var s = Of(f.FullName); if (s == null) continue;
                    s.Time = f.LastWriteTime; string id; if (car.TryGetValue(s.Hash, out id)) s.Car = id; if (part.TryGetValue(s.Hash, out id)) s.Part = id;
                    l.Add(s);
                }
            }
            catch { }
            return l;
        }

        // -- its picture --
        BitmapSource whole, small; byte[] sign;
        public CarSheet Pose(BitmapSource b) { whole = small = b; W = b.PixelWidth; H = b.PixelHeight; return this; }       // (pictures and tests)
        public BitmapSource Whole() { if (whole == null) whole = Read(1); return whole; }
        public BitmapSource Small() { if (small == null) small = Read(4); return small; }
        // step 4: one point for each block of 4 x 4.
        BitmapSource Read(int step)
        {
            byte[] b = File.ReadAllBytes(File1); int w = W, h = H; byte[] px = null;
            if (Dds) px = Dxt(b, step, ref w, ref h);
            else
            {
                using (var ms = new MemoryStream(b))
                {
                    BitmapSource f = BitmapDecoder.Create(ms, BitmapCreateOptions.PreservePixelFormat, BitmapCacheOption.OnLoad).Frames[0];
                    if (step > 1) f = new TransformedBitmap(f, new ScaleTransform(1.0 / step, 1.0 / step));
                    f = new FormatConvertedBitmap(f, PixelFormats.Bgr32, null, 0); w = f.PixelWidth; h = f.PixelHeight;
                    px = new byte[w * h * 4]; f.CopyPixels(px, w * 4, 0);
                }
            }
            if (px == null) throw new InvalidDataException("not a texture this window reads");
            var r = BitmapSource.Create(w, h, 96, 96, PixelFormats.Bgr32, null, px, w * 4); r.Freeze(); return r;
        }
        static uint U32(byte[] b, int o) { return (uint)(b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24); }
        // The first level of a DXT1, 3 or 5 file, without its alpha (on a car that is often no transparency but a mask).
        static byte[] Dxt(byte[] b, int step, ref int w, ref int h)
        {
            if (b.Length < 128 || U32(b, 0) != 0x20534444) return null;
            h = (int)U32(b, 12); w = (int)U32(b, 16); int off = 128; string cc = System.Text.Encoding.ASCII.GetString(b, 84, 4); int size;
            if (w < 4 || h < 4 || w > 8192 || h > 8192) return null;
            if (cc == "DX10") { if (b.Length < 148) return null; uint f = U32(b, 128); off = 148; if (f == 71 || f == 72) size = 8; else if (f == 74 || f == 75 || f == 77 || f == 78) size = 16; else return null; }
            else if (cc == "DXT1") size = 8; else if (cc == "DXT2" || cc == "DXT3" || cc == "DXT4" || cc == "DXT5") size = 16; else return null;
            int bw = (w + 3) / 4, bh = (h + 3) / 4; if (off + (long)bw * bh * size > b.Length) return null;
            int ow = step == 1 ? w : bw, oh = step == 1 ? h : bh; var o = new byte[ow * oh * 4]; var c = new int[12];
            for (int y = 0; y < bh; y++)
                for (int x = 0; x < bw; x++)
                {
                    int at = off + (y * bw + x) * size + size - 8; int a0 = b[at] | b[at + 1] << 8, a1 = b[at + 2] | b[at + 3] << 8; uint bits = U32(b, at + 4);
                    for (int i = 0; i < 2; i++) { int v = i == 0 ? a0 : a1, r = v >> 11, g = v >> 5 & 63, l = v & 31; c[i * 3] = l << 3 | l >> 2; c[i * 3 + 1] = g << 2 | g >> 4; c[i * 3 + 2] = r << 3 | r >> 2; }
                    bool four = size == 16 || a0 > a1;
                    for (int k = 0; k < 3; k++)
                    {
                        c[6 + k] = four ? (2 * c[k] + c[3 + k]) / 3 : (c[k] + c[3 + k]) / 2;
                        c[9 + k] = four ? (c[k] + 2 * c[3 + k]) / 3 : 0;
                    }
                    if (step == 1)
                    {
                        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++)
                        {
                            int px = x * 4 + i, py = y * 4 + j; if (px >= w || py >= h) continue;
                            int n = (int)(bits >> 2 * (j * 4 + i) & 3) * 3, d = (py * w + px) * 4;
                            o[d] = (byte)c[n]; o[d + 1] = (byte)c[n + 1]; o[d + 2] = (byte)c[n + 2]; o[d + 3] = 255;
                        }
                        continue;
                    }
                    int s0 = 0, s1 = 0, s2 = 0; for (int i = 0; i < 16; i++) { int n = (int)(bits >> 2 * i & 3) * 3; s0 += c[n]; s1 += c[n + 1]; s2 += c[n + 2]; }
                    int e = (y * bw + x) * 4; o[e] = (byte)(s0 / 16); o[e + 1] = (byte)(s1 / 16); o[e + 2] = (byte)(s2 / 16); o[e + 3] = 255;
                }
            w = ow; h = oh; return o;
        }

        // The game has the same sheet again in other sizes, for a car further away. They are told by their picture: 16 x 16 points of it.
        const int N = 16;
        byte[] Sign()
        {
            if (sign != null) return sign;
            var s = Small(); int w = s.PixelWidth, h = s.PixelHeight; if (w < N || h < N) return sign = new byte[0];
            var px = new byte[w * h * 4]; new FormatConvertedBitmap(s, PixelFormats.Bgr32, null, 0).CopyPixels(px, w * 4, 0);
            var r = new byte[N * N * 3];
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++)
            {
                int x0 = x * w / N, x1 = (x + 1) * w / N, y0 = y * h / N, y1 = (y + 1) * h / N; long a = 0, b = 0, c = 0; int n = (x1 - x0) * (y1 - y0);
                for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) { int d = (j * w + i) * 4; a += px[d]; b += px[d + 1]; c += px[d + 2]; }
                int e = (y * N + x) * 3; r[e] = (byte)(a / n); r[e + 1] = (byte)(b / n); r[e + 2] = (byte)(c / n);
            }
            return sign = r;
        }
        public List<CarSheet> Again(List<CarSheet> all)
        {
            var l = new List<CarSheet>(); byte[] me = Sign(); if (me.Length == 0) return l;
            double mean = 0, far = 0; foreach (byte v in me) mean += v; mean /= me.Length; foreach (byte v in me) far += Math.Abs(v - mean); if (far / me.Length < 6) return l;      // one colour: like too many others
            foreach (var x in all)
            {
                if (x.Hash == Hash || x.W * H != W * x.H || x.W < 64 || x.H < 64) continue;
                byte[] o; try { o = x.Sign(); } catch { continue; }
                if (o.Length != me.Length) continue;
                double d = 0; for (int i = 0; i < me.Length; i++) d += Math.Abs(me[i] - o[i]);
                if (d / me.Length < 3) l.Add(x);
            }
            return l;
        }
    }

    // Something that lies on a sheet. Its place is its middle; sizes are points of the game's texture.
    class LivPiece
    {
        public string Kind = "shape";                // shape, stripe, number, text, picture, design (LiveryDesigns.cs)
        public string What = "";                     // which shape, stripe, plate or font; a picture's file
        public string Font = "", Text = "";
        public double X, Y, W = 100, H = 100, Turn, Edge, See = 1;       // Edge: the outline, in hundredths of the shorter side
        public bool Flip, Off;
        public Color Colour = Colors.White, Second = Color.FromRgb(0x11, 0x13, 0x18);

        public static readonly string[] Shapes = { "box", "plate", "disc", "ring", "triangle", "star", "arrow", "bolt", "slant", "shield", "checks" };
        public static readonly string[] Stripes = { "one", "two", "three", "speed", "fade" };
        public static readonly string[] Plates = { "none", "disc", "box" };
        public static readonly string[] Fonts = { "Arial Black", "Impact", "Bahnschrift", "Segoe UI", "Franklin Gothic Medium", "Georgia", "Consolas", "Comic Sans MS", "Segoe Script" };

        public LivPiece Copy() { return (LivPiece)MemberwiseClone(); }
        public Dictionary<string, object> Out()
        {
            var d = new Dictionary<string, object> { { "kind", Kind }, { "what", What }, { "x", Round(X) }, { "y", Round(Y) }, { "w", Round(W) }, { "h", Round(H) }, { "turn", Round(Turn) }, { "edge", Round(Edge) }, { "see", Round(See) }, { "colour", Hex(Colour) }, { "second", Hex(Second) } };
            if (Font != "") d["font"] = Font; if (Text != "") d["text"] = Text; if (Flip) d["flip"] = true; if (Off) d["off"] = true;
            return d;
        }
        public static LivPiece In(Dictionary<string, object> d)
        {
            var p = new LivPiece { Kind = ModTools.Str(d, "kind"), What = ModTools.Str(d, "what"), Font = ModTools.Str(d, "font"), Text = ModTools.Str(d, "text"), X = Num(d, "x", 0), Y = Num(d, "y", 0), W = Num(d, "w", 100), H = Num(d, "h", 100),
                                   Turn = Num(d, "turn", 0), Edge = Num(d, "edge", 0), See = Num(d, "see", 1), Flip = ModTools.True(d, "flip"), Off = ModTools.True(d, "off") };
            Color c; if (Hex(ModTools.Str(d, "colour"), out c)) p.Colour = c; if (Hex(ModTools.Str(d, "second"), out c)) p.Second = c;
            p.W = Math.Max(1, Math.Min(20000, p.W)); p.H = Math.Max(1, Math.Min(20000, p.H)); p.See = Math.Max(0, Math.Min(1, p.See)); p.Edge = Math.Max(0, Math.Min(50, p.Edge));
            if (Array.IndexOf(Fonts, p.Font) < 0) p.Font = "";                 // (the name of a font can be a place on somebody's PC: only ours)
            if (p.Text.Length > 200) p.Text = p.Text.Substring(0, 200);  // (a text without an end would hold the launcher up)
            if (!Beside(p.What)) p.What = "";                           // (a picture lies beside the file, nowhere else)
            return p;
        }
        // A name and nothing more: no drive, no folder, no part of a file (a:b), none that Windows keeps for itself.
        public static bool Beside(string n) { return n.Length < 120 && n.IndexOfAny(Path.GetInvalidFileNameChars()) < 0 && n.IndexOf("..", StringComparison.Ordinal) < 0 && n.TrimEnd('.', ' ') == n && !Regex.IsMatch(n, @"^\s*(con|prn|aux|nul|com\d|lpt\d)\s*(\.|$)", RegexOptions.IgnoreCase); }
        static double Round(double v) { return Math.Round(v, 3); }
        static double Num(Dictionary<string, object> d, string k, double def)
        {
            double v; return double.TryParse(ModTools.Str(d, k), NumberStyles.Float, CultureInfo.InvariantCulture, out v) && !double.IsNaN(v) && Math.Abs(v) < 1e6 ? v : def;
        }
        public static string Hex(Color c) { return "#" + c.R.ToString("X2") + c.G.ToString("X2") + c.B.ToString("X2"); }
        public static bool Hex(string s, out Color c)
        {
            int v; c = Colors.White; s = (s ?? "").Trim().TrimStart('#');
            if (s.Length == 3) s = "" + s[0] + s[0] + s[1] + s[1] + s[2] + s[2];
            if (s.Length != 6 || !int.TryParse(s, NumberStyles.AllowHexSpecifier, CultureInfo.InvariantCulture, out v)) return false;
            c = Ui.Rgb(v); return true;
        }

        // -- where it is --
        public Matrix Place() { var m = new Matrix(); if (Flip) m.Scale(-1, 1); m.Rotate(Turn); m.Translate(X, Y); return m; }
        public bool Hit(Point p, double near) { var m = Place(); m.Invert(); p = m.Transform(p); return Math.Abs(p.X) <= Math.Max(W / 2, near) && Math.Abs(p.Y) <= Math.Max(H / 2, near); }

        // -- how it looks: the same for the window and for the file --
        static Geometry Shape(string s)
        {
            string d;
            switch (s)
            {
                case "plate": return new RectangleGeometry(new Rect(0, 0, 100, 100), 14, 14);
                case "disc": return new EllipseGeometry(new Point(50, 50), 50, 50);
                case "ring": return new CombinedGeometry(GeometryCombineMode.Exclude, new EllipseGeometry(new Point(50, 50), 50, 50), new EllipseGeometry(new Point(50, 50), 37, 37));
                case "triangle": d = "M50,0 L100,100 L0,100 Z"; break;
                case "star": d = "M50,0 L61.8,38.2 L100,38.2 L69.1,61.8 L80.9,100 L50,76.4 L19.1,100 L30.9,61.8 L0,38.2 L38.2,38.2 Z"; break;
                case "arrow": d = "M0,30 L58,30 L58,0 L100,50 L58,100 L58,70 L0,70 Z"; break;
                case "bolt": d = "M62,0 L8,58 L44,58 L30,100 L92,38 L54,38 Z"; break;
                case "slant": d = "M30,0 L100,0 L70,100 L0,100 Z"; break;
                case "shield": d = "M0,0 L100,0 L100,48 C100,76 74,92 50,100 C26,92 0,76 0,48 Z"; break;
                case "checks":
                    var g = new GeometryGroup();
                    for (int y = 0; y < 4; y++) for (int x = 0; x < 8; x++) if ((x + y & 1) == 0) g.Children.Add(new RectangleGeometry(new Rect(x * 12.5, y * 25, 12.5, 25)));
                    return g;
                case "two": d = "M0,0 L100,0 L100,38 L0,38 Z M0,62 L100,62 L100,100 L0,100 Z"; break;
                case "three": d = "M0,0 L100,0 L100,48 L0,48 Z M0,62 L100,62 L100,74 L0,74 Z M0,88 L100,88 L100,100 L0,100 Z"; break;
                case "speed": d = "M0,0 L100,0 L96,24 L0,24 Z M12,38 L93.7,38 L89.7,62 L12,62 Z M28,76 L87.3,76 L83.3,100 L28,100 Z"; break;
                default: return new RectangleGeometry(new Rect(0, 0, 100, 100));
            }
            return Geometry.Parse(d);
        }
        Geometry Fit(Geometry g, Rect from, Rect to)
        {
            var m = new Matrix(); m.Translate(-from.X, -from.Y); m.Scale(to.Width / Math.Max(1e-6, from.Width), to.Height / Math.Max(1e-6, from.Height)); m.Translate(to.X, to.Y);
            g = g.Clone(); if (g.Transform != null) m = g.Transform.Value * m;
            g.Transform = new MatrixTransform(m); return g;
        }
        Geometry Letters(string s)
        {
            var f = new Typeface(new FontFamily(Font == "" ? Fonts[0] : Font), FontStyles.Normal, FontWeights.Bold, FontStretches.Normal);
#pragma warning disable 618
            var t = new FormattedText(s, CultureInfo.InvariantCulture, FlowDirection.LeftToRight, f, 100, Brushes.Black);
#pragma warning restore 618
            return t.BuildGeometry(new Point());
        }
        // Width by height, for letters as they are.
        public double Ratio()
        {
            if (Kind == "number" && What != "none") return 1;
            var b = Letters(Text == "" ? "-" : Text).Bounds; return b.IsEmpty || b.Height <= 0 ? 1 : Math.Max(0.05, Math.Min(60, b.Width / b.Height));
        }
        static void Paint(DrawingContext dc, Geometry g, Brush fill, Color edge, double width)
        {
            if (width > 0.01) { var b = new SolidColorBrush(edge); dc.DrawGeometry(b, new Pen(b, width * 2) { LineJoin = PenLineJoin.Round }, g); }
            dc.DrawGeometry(fill, null, g);
        }
        public void Draw(DrawingContext dc, Func<string, BitmapSource> picture)
        {
            if (Off || See <= 0) return;
            dc.PushOpacity(See); dc.PushTransform(new MatrixTransform(Place()));
            var box = new Rect(-W / 2, -H / 2, W, H); double edge = Edge / 100 * Math.Min(W, H); var fill = new SolidColorBrush(Colour); var unit = new Rect(0, 0, 100, 100);
            if (Kind == "picture") { var b = picture(What); if (b != null) dc.DrawImage(b, box); }
            else if (Kind == "text") { var g = Letters(Text); if (!g.Bounds.IsEmpty) Paint(dc, Fit(g, g.Bounds, box), fill, Second, edge); }
            else if (Kind == "number")
            {
                bool plate = What != "none"; var g = Letters(Text);
                if (plate) Paint(dc, Fit(Shape(What), unit, box), fill, Second, edge);
                if (!g.Bounds.IsEmpty)
                {
                    Rect to = box;
                    if (plate) { double h = H * 0.56, w = h * g.Bounds.Width / g.Bounds.Height * W / H, k = Math.Min(1, W * 0.78 / w); to = new Rect(-w * k / 2, -h * k / 2, w * k, h * k); }
                    Paint(dc, Fit(g, g.Bounds, to), plate ? new SolidColorBrush(Second) : fill, Second, plate ? 0 : edge);
                }
            }
            else if (Kind == "design") { var g = LivDesign.Of(What); dc.DrawGeometry(fill, null, Fit(g[0], unit, box)); dc.DrawGeometry(new SolidColorBrush(Second), null, Fit(g[1], unit, box)); }
            else if (Kind == "stripe" && What == "fade")
                Paint(dc, new RectangleGeometry(box), new LinearGradientBrush(Colour, Color.FromArgb(0, Colour.R, Colour.G, Colour.B), 0), Second, 0);
            else Paint(dc, Fit(Shape(What), unit, box), fill, Second, edge);
            dc.Pop(); dc.Pop();
        }
    }

    // One sheet of a livery with its pieces, the last one on top.
    class LivDoc
    {
        public string Dir;                           // null: a new one without a name
        public readonly CarSheet Sheet;
        public List<LivPiece> Pieces = new List<LivPiece>();
        public LivPiece Now;                         // the one chosen
        public bool Changed;
        readonly List<string> back = new List<string>(), on = new List<string>(); string last = ""; DateTime at;
        readonly Dictionary<string, BitmapSource> pics = new Dictionary<string, BitmapSource>(StringComparer.OrdinalIgnoreCase);
        static JavaScriptSerializer Js1() { return new JavaScriptSerializer { MaxJsonLength = int.MaxValue }; }

        public LivDoc(string dir, CarSheet s) { Dir = dir; Sheet = s; }
        static string Layers(string dir) { return Path.Combine(dir, "layers"); }
        static string Own(string dir, string hash) { return Path.Combine(Layers(dir), hash + ".json"); }

        // A sheet opened: its pieces. A livery painted in another program, or someone else's, has only the finished picture: that becomes one piece.
        public void Load()
        {
            if (Dir == null) return;
            string f = Finished(Dir, Sheet.Hash), own = Own(Dir, Sheet.Hash);
            // (painted over since in another program: that is what counts)
            if (File.Exists(own) && (f == null || File.GetLastWriteTimeUtc(f) < File.GetLastWriteTimeUtc(own).AddSeconds(10))) { if (new FileInfo(own).Length > 16 << 20) throw new InvalidDataException("the file with the pieces is too large"); Take(File.ReadAllText(own)); Fits(); return; }
            if (f == null) return;
            string name = Bring(f); if (name == null) return;
            Pieces.Add(new LivPiece { Kind = "picture", What = name, X = Sheet.W / 2.0, Y = Sheet.H / 2.0, W = Sheet.W, H = Sheet.H });
        }
        // More than can be held: nothing is loaded.
        void Fits()
        {
            if (Pieces.Count > 1000) throw new InvalidDataException("too many pieces"); long all = 0; var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var p in Pieces) if (p.Kind == "picture" && p.What != "" && seen.Add(p.What)) { string f = Path.Combine(Layers(Dir), p.What); if (!File.Exists(f)) continue; try { using (var s = File.OpenRead(f)) { var b = BitmapDecoder.Create(s, BitmapCreateOptions.DelayCreation, BitmapCacheOption.None).Frames[0]; double k = Shrink(b.PixelWidth, b.PixelHeight); all += (long)(b.PixelWidth * k * (b.PixelHeight * k)); } } catch { } if (all > 120000000) throw new InvalidDataException("its pictures are too large"); }
        }
        static double Shrink(int w, int h) { return Math.Min(1, 4096.0 / Math.Max(w, h)); }
        static string Finished(string dir, string hash) { var f = Finisheds(dir, hash); return f.Length == 0 ? null : f[0]; }
        static string[] Finisheds(string dir, string hash)
        {
            if (!Directory.Exists(dir)) return new string[0];
            var l = Directory.GetFiles(dir, hash + "*.png"); Array.Sort(l, StringComparer.OrdinalIgnoreCase); return l;
        }
        // The textures a livery changes, without those that only repeat one of them in another size.
        public static List<string> Of(string dir)
        {
            var l = new List<string>(); if (dir == null || !Directory.Exists(dir)) return l;
            foreach (string f in Directory.GetFiles(dir, "*.png")) { var m = Regex.Match(Path.GetFileName(f), "^[0-9A-Fa-f]{16}"); if (m.Success && !l.Contains(m.Value.ToUpperInvariant())) l.Add(m.Value.ToUpperInvariant()); }
            foreach (string h in l.ToArray())
            {
                string own = Own(dir, h); if (!File.Exists(own)) continue;
                try { foreach (string a in Js.Strings(ModTools.Json(new FileInfo(own).Length > 16 << 20 ? "" : File.ReadAllText(own)), "again")) if (Regex.IsMatch(a, "^[0-9A-Fa-f]{16}\\z") && !File.Exists(Own(dir, a))) l.Remove(a); } catch { }
            }
            return l;
        }

        // -- the player's pictures: kept in memory until the livery is saved --
        readonly Dictionary<string, byte[]> bring = new Dictionary<string, byte[]>(StringComparer.OrdinalIgnoreCase);
        // Its name here, or null when it is no picture.
        public string Bring(string file)
        {
            try
            {
                byte[] b = File.ReadAllBytes(file); string end = Path.GetExtension(file).ToLowerInvariant(), name = Path.GetFileNameWithoutExtension(file);
                foreach (char c in Path.GetInvalidFileNameChars()) name = name.Replace(c, '_');
                if (name.Length > 60) name = name.Substring(0, 60);
                string n = name + end; int k = 2;
                while (pics.ContainsKey(n) || bring.ContainsKey(n) || Dir != null && File.Exists(Path.Combine(Layers(Dir), n))) n = name + " " + k++ + end;
                pics[n] = Picture(b); bring[n] = b; return n;
            }
            catch { return null; }
        }
        static BitmapSource Picture(byte[] b)
        {
            using (var ms = new MemoryStream(b))
            {
                int w, h; using (var m2 = new MemoryStream(b)) { var f = BitmapDecoder.Create(m2, BitmapCreateOptions.DelayCreation, BitmapCacheOption.None).Frames[0]; w = f.PixelWidth; h = f.PixelHeight; } if ((long)w * h > 200000000) throw new InvalidDataException("too large"); double k = Shrink(w, h);
                var i = new BitmapImage(); i.BeginInit(); i.CacheOption = BitmapCacheOption.OnLoad; i.StreamSource = ms; if (k < 1) i.DecodePixelWidth = Math.Max(1, (int)(w * k)); i.EndInit(); i.Freeze(); return i;
            }
        }
        public BitmapSource Pic(string name)
        {
            BitmapSource b; if (string.IsNullOrEmpty(name)) return null; if (pics.TryGetValue(name, out b)) return b;
            try { b = Dir == null ? null : Picture(File.ReadAllBytes(Path.Combine(Layers(Dir), name))); } catch { b = null; }
            pics[name] = b; return b;
        }
        public void PoseCopy(string name, BitmapSource b) { pics[name] = b; }

        // -- back and forth --
        string Text(List<CarSheet> again = null)
        {
            var l = new ArrayList(); foreach (var p in Pieces) l.Add(p.Out());
            var a = new ArrayList(); if (again != null) foreach (var s in again) a.Add(s.Hash);
            return Js1().Serialize(new Dictionary<string, object> { { "w", Sheet.W }, { "h", Sheet.H }, { "again", a }, { "pieces", l } });
        }
        void Take(string t)
        {
            int n = Now == null ? -1 : Pieces.IndexOf(Now); Pieces = new List<LivPiece>();
            foreach (var d in ModTools.Rows(ModTools.Json(t), "pieces")) Pieces.Add(LivPiece.In(d));
            Now = n >= 0 && n < Pieces.Count ? Pieces[n] : null;
        }
        // Before something changes. what: a slider that moves on, or a key held down, is one step.
        public void Step(string what)
        {
            Changed = true; var now = DateTime.Now; string id = what == "" ? "" : what + Pieces.IndexOf(Now);
            if (id != "" && id == last && (now - at).TotalMilliseconds < 900) { at = now; return; }
            last = id; at = now; on.Clear(); back.Add(Text()); if (back.Count > 200) back.RemoveAt(0);
        }
        public bool CanBack { get { return back.Count > 0; } }
        public bool CanOn { get { return on.Count > 0; } }
        public bool Back() { return Go(back, on); }
        public bool Forth() { return Go(on, back); }
        bool Go(List<string> from, List<string> to)
        {
            if (from.Count == 0) return false;
            to.Add(Text()); string t = from[from.Count - 1]; from.RemoveAt(from.Count - 1); Take(t); last = ""; Changed = true; return true;
        }

        // -- pieces --
        public LivPiece Add(string kind, Point at, string what)
        {
            Step(""); double u = Math.Min(Sheet.W, Sheet.H) / 4.0;
            var p = new LivPiece { Kind = kind, X = at.X, Y = at.Y, W = u, H = u, What = what };
            if (kind == "shape") { if (p.What == "") p.What = "disc"; }
            else if (kind == "stripe") { if (p.What == "") p.What = "two"; p.W = u * 3; p.H = u / 2.5; }
            else if (kind == "number") { p.What = "disc"; p.Text = "7"; }
            else if (kind == "text") { p.What = ""; p.Text = "GT5"; p.H = u / 2; p.W = p.H * p.Ratio(); }
            else if (kind == "picture") { var b = Pic(what); if (b != null) { double r = (double)b.PixelWidth / b.PixelHeight; if (r > 1) p.H = p.W / r; else p.W = p.H * r; } }
            else if (kind == "design") { if (p.What == "") p.What = LivDesign.All[0]; p.X = Sheet.W / 2.0; p.Y = Sheet.H / 2.0; p.W = Sheet.W; p.H = Sheet.H; p.Colour = Ui.Rgb(LivDesign.Pairs[0][0]); p.Second = Ui.Rgb(LivDesign.Pairs[0][1]); Pieces.Insert(0, p); Now = p; return p; }      // (under everything else)
            Pieces.Add(p); Now = p; return p;
        }
        // One to begin with: a design in two colours that go together, and a number on it. All of it is one step back.
        public void Ready(string design, int[] pair, string number)
        {
            Add("design", new Point(), design); Now.Colour = Ui.Rgb(pair[0]); Now.Second = Ui.Rgb(pair[1]); double u = Math.Min(Sheet.W, Sheet.H) * 0.3;
            var p = new LivPiece { Kind = "number", What = "disc", Text = number, X = Sheet.W / 2.0, Y = Sheet.H / 2.0, W = u, H = u, Colour = Colors.White, Second = Ui.Rgb(0x111318), Edge = 5 }; Pieces.Add(p); Now = null;
        }
        // Other words: as high as before, and as wide as they are.
        public void Words(LivPiece p, string text, string font)
        {
            double was = p.Ratio(); p.Text = text; p.Font = font; if (p.Kind == "text" || p.What == "none") p.W = Math.Max(1, p.W * p.Ratio() / was);
        }
        public void Order(LivPiece p, int d) { int i = Pieces.IndexOf(p), k = i + d; if (i < 0 || k < 0 || k >= Pieces.Count) return; Step(""); Pieces.RemoveAt(i); Pieces.Insert(k, p); }
        public void Remove(LivPiece p) { int i = Pieces.IndexOf(p); if (i < 0) return; Step(""); Pieces.RemoveAt(i); Now = Pieces.Count == 0 ? null : Pieces[Math.Min(i, Pieces.Count - 1)]; }
        public LivPiece Twice(LivPiece p) { Step(""); var c = p.Copy(); double u = Math.Min(Sheet.W, Sheet.H) / 24.0; c.X += u; c.Y += u; Pieces.Insert(Pieces.IndexOf(p) + 1, c); Now = c; return c; }

        // -- the file --
        public static int Times(int w, int h) { int m = Math.Max(w, h); return m <= 512 ? 4 : m <= 2048 ? 2 : 1; }
        public BitmapSource Render(int w, int h)
        {
            var v = new DrawingVisual(); RenderOptions.SetBitmapScalingMode(v, BitmapScalingMode.HighQuality);
            using (var dc = v.RenderOpen())
            {
                dc.PushClip(new RectangleGeometry(new Rect(0, 0, w, h))); dc.PushTransform(new ScaleTransform((double)w / Sheet.W, (double)h / Sheet.H));
                foreach (var p in Pieces) p.Draw(dc, Pic);
                dc.Pop(); dc.Pop();
            }
            var b = new RenderTargetBitmap(w, h, 96, 96, PixelFormats.Pbgra32); b.Render(v); b.Freeze(); return b;
        }
        static void Write(string file, byte[] b) { string t = file + ".tmp"; File.WriteAllBytes(t, b); if (File.Exists(file)) File.Delete(file); File.Move(t, file); }
        static byte[] Png(BitmapSource b)
        {
            var p = new PngBitmapEncoder(); p.Frames.Add(BitmapFrame.Create(new FormatConvertedBitmap(b, PixelFormats.Bgra32, null, 0)));
            using (var ms = new MemoryStream()) { p.Save(ms); return ms.ToArray(); }
        }
        // The livery's files. again: the same sheet in other sizes, which gets the same pieces.
        public void Save(List<CarSheet> again)
        {
            string layers = Layers(Dir); Directory.CreateDirectory(layers);
            string js = Path.Combine(Dir, "livery.json");
            if (!File.Exists(js)) File.WriteAllText(js, Js1().Serialize(new Dictionary<string, object> { { "name", Path.GetFileName(Dir) }, { "author", "" }, { "car", Sheet.Car }, { "notes", "" } }));
            foreach (var p in Pieces) { byte[] b; if (p.Kind == "picture" && bring.TryGetValue(p.What, out b)) { Write(Path.Combine(layers, p.What), b); bring.Remove(p.What); } }
            bool any = Pieces.Exists(delegate (LivPiece p) { return !p.Off && p.See > 0; });
            var to = new List<CarSheet> { Sheet };
            if (again != null) { again = again.FindAll(delegate (CarSheet x) { return !File.Exists(Own(Dir, x.Hash)); }); to.AddRange(again); }      // (one with pieces of its own stays as it is)
            foreach (var s in to)
            {
                foreach (string f in Finisheds(Dir, s.Hash)) File.Delete(f);       // (one picture for a texture: the first by name would win)
                if (!any) continue;
                int k = Times(s.W, s.H); Write(Path.Combine(Dir, s.Hash + "_" + s.W + "x" + s.H + ".png"), Png(Render(s.W * k, s.H * k)));
            }
            Write(Own(Dir, Sheet.Hash), System.Text.Encoding.UTF8.GetBytes(Text(again)));       // (last: younger than its pictures)
            Changed = false;
        }
    }
}
