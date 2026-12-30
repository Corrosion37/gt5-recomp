// The game's own small pictures: a photo of each car, a map and a photo of each track. The game writes them out of the player's own disc
// into one file on this PC (GT5\mods\pictures.pak, src\gt5_lists.h says how it is laid out) beside its first start, or when a window here
// asks for the cars (Cars.cs). Without that file a car shows its first letters and the windows work as before.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    static class GamePics
    {
        class At { public long Where; public int Size; }
        static Dictionary<string, At> list; static string file = "", sig = "";
        static readonly Dictionary<string, BitmapSource> made = new Dictionary<string, BitmapSource>();
        static readonly LinkedList<string> used = new LinkedList<string>();       // the ones asked for last stay in memory
        const int Keep = 400;

        public static string FileOf(Paths p) { return Path.Combine(p.Mods, "pictures.pak"); }
        static void Look(Paths p)
        {
            string f = FileOf(p), s = f + (File.Exists(f) ? "|" + File.GetLastWriteTimeUtc(f).Ticks : "");
            if (s == sig) return;
            sig = s; file = f; list = new Dictionary<string, At>(StringComparer.Ordinal); colours.Clear(); made.Clear(); used.Clear();
            try
            {
                if (!File.Exists(f)) return;
                using (var r = new FileStream(f, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
                {
                    var h = new byte[12]; if (r.Read(h, 0, 12) != 12 || Encoding.ASCII.GetString(h, 0, 4) != "G5PK") return;
                    int n = BitConverter.ToInt32(h, 4), size = BitConverter.ToInt32(h, 8); if (n < 0 || n > 20000 || size < 0 || size > 4 << 20) return;
                    r.Position = r.Length - size; var b = new byte[size]; int got = 0, k; while (got < size && (k = r.Read(b, got, size - got)) > 0) got += k;
                    if (got != size) return;
                    foreach (string l in Encoding.ASCII.GetString(b).Split('\n'))      // (its first line says of which game files it is)
                    {
                        var c = l.Split('\t'); long at; int len;
                        if (c.Length == 3 && !l.StartsWith("#", StringComparison.Ordinal) && long.TryParse(c[1], out at) && int.TryParse(c[2], out len) && len > 256 && len < 1 << 20 && at >= 12 && at + len <= r.Length - size) { list[c[0]] = new At { Where = at, Size = len }; Colour(c[0]); }
                    }
                }
            }
            catch { }
        }

        // A car has a photo in each of its colours ("car/<label>_<two digits>"): which there are, the first one is the car's picture.
        static readonly Dictionary<string, List<int>> colours = new Dictionary<string, List<int>>(StringComparer.Ordinal);
        static void Colour(string name)
        {
            int i = name.LastIndexOf('_'), n; if (!name.StartsWith("car/", StringComparison.Ordinal) || i < 5 || !int.TryParse(name.Substring(i + 1), out n)) return;
            string car = name.Substring(4, i - 4); List<int> l; if (!colours.TryGetValue(car, out l)) colours[car] = l = new List<int>(); l.Add(n); l.Sort();
        }
        public static IList<int> Colours(Paths p, string label) { Look(p); List<int> l; return label != null && colours.TryGetValue(label, out l) ? (IList<int>)l : new int[0]; }
        public static BitmapSource Car(Paths p, string label, int colour) { return Get(p, "car/" + label + "_" + colour.ToString("00")) ?? Car(p, label); }
        public static bool Any(Paths p) { Look(p); return list.Count > 0; }

        // An A-Spec event as the game calls it (101 = r101.xml), in the language in use, else in English; "" when it isn't known.
        static readonly Dictionary<string, string[]> events = new Dictionary<string, string[]>(StringComparer.Ordinal); static string eventsOf = "";
        public static string Event(Paths p, int file)
        {
            Look(p);
            if (eventsOf != sig)
            {
                eventsOf = sig; events.Clear(); At a;
                try
                {
                    if (list.TryGetValue("text/events", out a)) using (var r = new FileStream(GamePics.file, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
                    {
                        r.Position = a.Where; var b = new byte[a.Size]; int got = 0, k; while (got < b.Length && (k = r.Read(b, got, b.Length - got)) > 0) got += k;
                        if (got == b.Length) foreach (string l in Encoding.UTF8.GetString(b).Split('\n')) { var c = l.Split('\t'); if (c.Length > 1) events[c[0]] = c; }
                    }
                }
                catch { events.Clear(); }
            }
            string[] e; if (!events.TryGetValue("r" + file.ToString(CultureInfo.InvariantCulture), out e)) return "";
            int at = 1 + Math.Max(0, Array.IndexOf(T.Codes, T.Lang)); return at < e.Length && e[at] != "" ? e[at] : e[1];
        }

        public static bool Has(Paths p, string name) { Look(p); return list.ContainsKey(name); }
        public static BitmapSource Car(Paths p, string label) { var l = Colours(p, label); return l.Count == 0 ? null : Get(p, "car/" + label + "_" + l[0].ToString("00")); }
        public static BitmapSource Map(Paths p, string track) { return Track(p, "map/", track); }
        // (the game keeps a photo with a clear edge around it: 480 x 270 out of 680 x 320)
        public static BitmapSource Photo(Paths p, string track)
        {
            var b = Track(p, "photo/", track); if (b == null || b.PixelWidth != 680 || b.PixelHeight != 320) return b;
            var c = new CroppedBitmap(b, new Int32Rect(101, 26, 478, 268)); c.Freeze(); return c;
        }
        // A version of a track (wet, day and night, driven the other way) has the picture of the track where it has none of its own.
        static BitmapSource Track(Paths p, string kind, string t)
        {
            if (string.IsNullOrEmpty(t)) return null;
            if (t.StartsWith("r_", StringComparison.Ordinal)) t = t.Substring(2);
            Look(p);
            for (;;)
            {
                var b = Get(p, kind + t); if (b != null) return b;
                int i = t.LastIndexOf('_'); if (i < 1) break;
                t = t.Substring(0, i);
            }
            foreach (string k in list.Keys) if (k.StartsWith(kind + t + "_", StringComparison.Ordinal)) return Get(p, k);      // ("sarthe2009" has pictures by night and by day and night only)
            return null;
        }

        static BitmapSource Get(Paths p, string name)
        {
            Look(p); BitmapSource b; At a;
            if (made.TryGetValue(name, out b)) { used.Remove(name); used.AddFirst(name); return b; }
            if (!list.TryGetValue(name, out a)) return null;
            try
            {
                var d = new byte[a.Size]; int got = 0, k;
                using (var r = new FileStream(file, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) { r.Position = a.Where; while (got < d.Length && (k = r.Read(d, got, d.Length - got)) > 0) got += k; }
                b = Read(d);
            }
            catch { b = null; }
            made[name] = b; used.AddFirst(name);
            if (used.Count > Keep) { made.Remove(used.Last.Value); used.RemoveLast(); }
            return b;
        }

        // -- the game's picture files ("TXS3"): one texture in 4 x 4 blocks --
        static int U16(byte[] d, int o) { return d[o] << 8 | d[o + 1]; }
        static int U32(byte[] d, int o) { return d[o] << 24 | d[o + 1] << 16 | d[o + 2] << 8 | d[o + 3]; }
        public static BitmapSource Read(byte[] d)
        {
            if (d == null || d.Length < 0x100 || U32(d, 0) != 0x54585333) return null;
            int t = U32(d, 0x1C); if (t < 0 || t + 0x18 > d.Length) return null;
            int at = U32(d, t), kind = d[t + 9], w = U16(d, t + 12), h = U16(d, t + 14);
            bool one = kind == 0xA6, five = kind == 0xA8; if ((!one && !five) || w < 4 || h < 4 || w > 2048 || h > 2048) return null;
            int bw = (w + 3) / 4, bh = (h + 3) / 4, size = one ? 8 : 16; if (at < 0 || at + bw * bh * size > d.Length) return null;
            var o = new byte[w * h * 4]; var c = new byte[16]; var a = new byte[8];
            for (int y = 0; y < bh; y++)
                for (int x = 0; x < bw; x++)
                {
                    int b = at + (y * bw + x) * size; long alpha = 0;
                    if (five)
                    {
                        a[0] = d[b]; a[1] = d[b + 1];
                        for (int i = 1; i < 7; i++) a[i + 1] = (byte)(a[0] > a[1] ? ((7 - i) * a[0] + i * a[1]) / 7 : i < 5 ? ((5 - i) * a[0] + i * a[1]) / 5 : i == 5 ? 0 : 255);
                        for (int i = 0; i < 6; i++) alpha |= (long)d[b + 2 + i] << 8 * i;
                        b += 8;
                    }
                    int c0 = d[b] | d[b + 1] << 8, c1 = d[b + 2] | d[b + 3] << 8; Colour(c, 0, c0); Colour(c, 4, c1);
                    bool four = five || c0 > c1;
                    for (int i = 0; i < 3; i++) { c[8 + i] = (byte)(four ? (2 * c[i] + c[4 + i]) / 3 : (c[i] + c[4 + i]) / 2); c[12 + i] = (byte)(four ? (c[i] + 2 * c[4 + i]) / 3 : 0); }
                    c[11] = 255; c[15] = (byte)(four ? 255 : 0);
                    uint bits = (uint)(d[b + 4] | d[b + 5] << 8 | d[b + 6] << 16 | d[b + 7] << 24);
                    for (int i = 0; i < 16; i++)
                    {
                        int px = x * 4 + (i & 3), py = y * 4 + (i >> 2); if (px >= w || py >= h) continue;
                        int q = (int)(bits >> 2 * i & 3) * 4, to = (py * w + px) * 4, al = five ? a[(int)(alpha >> 3 * i & 7)] : c[q + 3];
                        for (int k = 0; k < 3; k++) o[to + k] = (byte)(c[q + k] * al / 255);
                        o[to + 3] = (byte)al;
                    }
                }
            var r = BitmapSource.Create(w, h, 96, 96, PixelFormats.Pbgra32, null, o, w * 4); r.Freeze(); return r;
        }
        static void Colour(byte[] c, int at, int v)
        {
            int r = v >> 11 & 31, g = v >> 5 & 63, b = v & 31;
            c[at] = (byte)(b << 3 | b >> 2); c[at + 1] = (byte)(g << 2 | g >> 4); c[at + 2] = (byte)(r << 3 | r >> 2); c[at + 3] = 255;
        }

        // A picture in a rounded frame; without one the frame itself.
        public static Border Frame(BitmapSource b, double w, double h, double round)
        {
            var f = new Border { Width = w, Height = h, CornerRadius = new CornerRadius(round), Background = Ui.Card };
            if (b != null) { var i = new ImageBrush(b) { Stretch = Stretch.UniformToFill }; RenderOptions.SetBitmapScalingMode(i, BitmapScalingMode.HighQuality); f.Background = i; }
            return f;
        }
    }
}
