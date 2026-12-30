// GT5 Course Maker: trees, bushes and grass for the 3D view, and the textures it needs, all made here at the start: leaves are
// drawn dot by dot, a tree is a trunk with leaf cards around it. Nothing is read from the game or from a file.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

namespace Gt5CourseMaker
{
    static class Plants
    {
        public const int Leaf = 256, Noise = 512, BoardW = 512, BoardH = 128, Boards = 16;

        // A tree as triangles: place, normal, { u, v, how deep in the crown (0 inside .. 1 outside), leaf picture (-1: bark) }.
        public static Mesh Make(Plant p, uint seed)
        {
            var m = new Mesh(); var r = new Rng(seed);
            double top = p.Shape == Plant.Umbrella ? p.Trunk + 1.5 : p.Height * (p.Shape == Plant.Cone ? 0.9 : 0.72), foot = Math.Max(0.05, p.Height * 0.02);
            if (p.Shape != Plant.Bush)
            {
                int first = 0; const int C = 6;
                double bx = r.Range(-0.4, 0.4), bz = r.Range(-0.4, 0.4);
                for (int k = 0; k <= 3; k++)
                    for (int i = 0; i <= C; i++)
                    {
                        double a = i * 6.2832 / C, f = k / 3.0, q = foot * (1.15 - 0.8 * f) * (k == 0 ? 1.5 : 1);
                        m.Add(Math.Cos(a) * q + bx * f * f, top * f, Math.Sin(a) * q + bz * f * f, Math.Cos(a), 0, Math.Sin(a), i / (double)C, f * 5, 0.5, -1);
                    }
                for (int k = 0; k < 3; k++) for (int i = 0; i < C; i++) { int a = first + k * (C + 1) + i; m.Quad(a, a + C + 1, a + C + 2, a + 1); }
            }
            double cy = 0, h = p.Height, w = p.Width / 2;
            for (int k = 0; k < p.Cards; k++)
            {
                double a = r.Next() * 6.2832, u = r.Next(), x, y, z, size = p.CardSize * r.Range(0.75, 1.25), out0;
                double nx, ny, nz;
                if (p.Shape == Plant.Cone)
                {
                    // whorls of drooping branches
                    double f = Math.Pow(u, 0.8); int ring = (int)(f * 11); f = (ring + 0.5 + r.Range(-0.25, 0.25)) / 11;
                    double rad = w * (1 - f) * (0.92 + 0.16 * r.Next()) + 0.25, q = Math.Sqrt(r.Next()) * 0.75 + 0.25;
                    y = p.Trunk + (h - p.Trunk) * f - q * rad * 0.28; x = Math.Cos(a) * rad * q; z = Math.Sin(a) * rad * q; size *= 0.5 + 0.7 * (1 - f);
                    out0 = q; nx = Math.Cos(a) * 0.75; ny = 0.65; nz = Math.Sin(a) * 0.75; cy = y;
                }
                else if (p.Shape == Plant.Column)
                {
                    double f = u, rad = w * Math.Pow(Math.Sin(Math.PI * Math.Min(1, 0.12 + f * 0.86)), 0.7), q = 0.55 + 0.45 * r.Next();
                    y = p.Trunk + (h - p.Trunk) * f; x = Math.Cos(a) * rad * q; z = Math.Sin(a) * rad * q; out0 = q; nx = Math.Cos(a); ny = 0.35; nz = Math.Sin(a);
                }
                else
                {
                    // a ball, flat for an umbrella pine; clumps make it less even
                    double c = 2 * u - 1, s = Math.Sqrt(1 - c * c), q = Math.Pow(r.Next(), 0.4);
                    double ry = p.Shape == Plant.Umbrella ? (h - p.Trunk) / 2 * 0.8 : (h - p.Trunk) / 2, mid = p.Trunk + (h - p.Trunk) / 2;
                    double clump = 0.8 + 0.28 * Math.Sin(a * 3 + c * 4 + seed) * Math.Cos(c * 5 + seed * 2);
                    x = Math.Cos(a) * s * w * q * clump; z = Math.Sin(a) * s * w * q * clump; y = mid + c * ry * q * clump;
                    if (p.Shape == Plant.Umbrella && c < 0) y = mid + c * ry * 0.35 * q;
                    if (p.Shape == Plant.Bush) y = Math.Max(size * 0.3, y);
                    out0 = q; nx = Math.Cos(a) * s; ny = c * 0.8 + 0.35; nz = Math.Sin(a) * s;
                }
                double nl = Math.Sqrt(nx * nx + ny * ny + nz * nz); nx /= nl; ny /= nl; nz /= nl;
                // the card itself lies anywhere, more or less facing out; its light comes from the crown's shape
                double fx = nx + r.Range(-0.8, 0.8), fy = ny * 0.6 + r.Range(-0.7, 0.7), fz = nz + r.Range(-0.8, 0.8);
                if (p.Shape == Plant.Cone) { double lean = k % 3 == 0 ? 1.1 : 0.42; fx = Math.Cos(a) * lean + r.Range(-0.22, 0.22); fz = Math.Sin(a) * lean + r.Range(-0.22, 0.22); fy = 0.85; }      // sprays lying on the branches
                double fl = Math.Sqrt(fx * fx + fy * fy + fz * fz); fx /= fl; fy /= fl; fz /= fl;
                double sx = -fz, sz = fx, sl = Math.Max(1e-6, Math.Sqrt(sx * sx + sz * sz)); sx /= sl; sz /= sl;
                double ux = fy * sz, uy = fz * sx - fx * sz, uz = -fy * sx;
                double t = p.Shape == Plant.Cone ? r.Range(-0.25, 0.25) : r.Next() * 6.2832, ct = Math.Cos(t), st = Math.Sin(t);
                double hx = sx * ct + ux * st, hy = uy * st, hz = sz * ct + uz * st, vx = ux * ct - sx * st, vy = uy * ct, vz = uz * ct - sz * st;
                double deep = Math.Max(0, Math.Min(1, 0.25 + 0.75 * out0)) * (0.72 + 0.28 * Math.Min(1, (y - p.Trunk) / Math.Max(1, h - p.Trunk) * 1.3)), e = size / 2;
                int i0 = m.Count;
                m.Add(x - hx * e - vx * e, y - hy * e - vy * e, z - hz * e - vz * e, nx, ny, nz, 0, 1, deep, p.Leaf); m.Add(x + hx * e - vx * e, y + hy * e - vy * e, z + hz * e - vz * e, nx, ny, nz, 1, 1, deep, p.Leaf);
                m.Add(x + hx * e + vx * e, y + hy * e + vy * e, z + hz * e + vz * e, nx, ny, nz, 1, 0, deep, p.Leaf); m.Add(x - hx * e + vx * e, y - hy * e + vy * e, z - hz * e + vz * e, nx, ny, nz, 0, 0, deep, p.Leaf);
                m.Quad(i0, i0 + 1, i0 + 2, i0 + 3);
            }
            return m;
        }

        // Leaf pictures: 0 broad leaves, 1 needles, 2 a tuft of grass, 3 fine clumps. Bytes are R G B A; the green is a grey the shader colours.
        public static byte[] Leaves(int which)
        {
            int n = Leaf; var d = new byte[n * n * 4]; var r = new Rng(77u + (uint)which);
            for (int i = 0; i < n * n; i++) { d[4 * i] = d[4 * i + 1] = d[4 * i + 2] = 120; }
            if (which == 0)
                for (int k = 0; k < 620; k++)
                {
                    double a = r.Next() * 6.2832, q = Math.Sqrt(r.Next()) * 0.44, x = 0.5 + Math.Cos(a) * q, y = 0.5 + Math.Sin(a) * q, t = a + r.Range(-1.2, 1.2), l = r.Range(0.017, 0.031), v = r.Range(0.42, 1.0);
                    Stamp(d, n, x, y, Math.Cos(t), Math.Sin(t), l, l * 0.55, v);
                }
            else if (which == 1)
                for (int k = 0; k < 15; k++)
                {
                    // twigs hanging from a branch, with needles on both sides
                    double x0 = 0.5 + r.Range(-0.06, 0.06), y0 = 0.05 + 0.02 * k, dirx = (k % 2 == 0 ? 1 : -1) * r.Range(0.5, 1), diry = r.Range(0.5, 1.1), l = r.Range(0.3, 0.5); double dl = Math.Sqrt(dirx * dirx + diry * diry); dirx /= dl; diry /= dl;
                    for (int q = 0; q < 46; q++)
                    {
                        double f = q / 46.0, x = x0 + dirx * l * f, y = y0 + diry * l * f + 0.05 * f * f, side = q % 2 == 0 ? 1 : -1, ex = dirx * 0.7 - diry * side, ey = diry * 0.7 + dirx * side, el = Math.Sqrt(ex * ex + ey * ey), nl = 0.045 * (1 - 0.5 * f);
                        Stamp(d, n, x + ex / el * nl * 0.7, y + ey / el * nl * 0.7, ex / el, ey / el, nl, 0.0075, r.Range(0.5, 1));
                    }
                }
            else if (which == 3)
                for (int k = 0; k < 900; k++)
                {
                    // fine green in clumps, all of it pointing up and out
                    double a = r.Next() * 6.2832, q = Math.Sqrt(r.Next()) * 0.42; q *= 0.75 + 0.25 * Math.Sin(a * 7 + 1); double x = 0.5 + Math.Cos(a) * q, y = 0.5 + Math.Sin(a) * q, t = -1.57 + (x - 0.5) * 2.4 + r.Range(-0.6, 0.6);
                    Stamp(d, n, x, y, Math.Cos(t), Math.Sin(t), r.Range(0.014, 0.034), r.Range(0.005, 0.009), r.Range(0.35, 1) * (1.05 - 0.45 * (y - 0.1)));
                }
            else
                for (int k = 0; k < 64; k++)
                {
                    double x = r.Range(0.2, 0.8), h = r.Range(0.35, 0.95), bend = (x - 0.5) * 0.7 + r.Range(-0.22, 0.22), v = r.Range(0.55, 1), w = r.Range(0.006, 0.013);
                    for (double f = 0; f < 1; f += 0.01) { double px = 0.5 + (x - 0.5) * 0.7 + bend * f * f, py = 1 - h * f; Stamp(d, n, px, py, 0, 1, 0.008, w * (1 - 0.85 * f), v * (0.55 + 0.45 * f)); }
                }
            // colour runs out under the see-through dots, so edges don't turn grey
            return d;
        }
        static void Stamp(byte[] d, int n, double cx, double cy, double ax, double ay, double l, double w, double v)
        {
            int r = (int)Math.Ceiling(Math.Max(l, w) * n) + 1, x0 = (int)(cx * n), y0 = (int)(cy * n);
            for (int y = Math.Max(0, y0 - r); y <= Math.Min(n - 1, y0 + r); y++)
                for (int x = Math.Max(0, x0 - r); x <= Math.Min(n - 1, x0 + r); x++)
                {
                    double dx = (x + 0.5) / n - cx, dy = (y + 0.5) / n - cy, u = dx * ax + dy * ay, s = -dx * ay + dy * ax, e = (u * u) / (l * l) + (s * s) / (w * w), a = Math.Max(0, Math.Min(1, (1 - Math.Sqrt(e)) * Math.Max(1.2, w * n) + 0.5));
                    if (a <= 0) continue;
                    int i = 4 * (y * n + x); double g = v * (0.82 + 0.18 * u / l) * (Math.Abs(s) < w * 0.14 ? 0.86 : 1) * 255;
                    for (int k = 0; k < 3; k++) d[i + k] = (byte)(d[i + k] + (g - d[i + k]) * a);
                    d[i + 3] = (byte)Math.Max(d[i + 3], a * 255);
                }
        }

        // Four different kinds of unevenness that repeat without a seam: fine grain, soft clouds, cracks and pebbles, broad patches.
        public static byte[] Rough()
        {
            int n = Noise; var d = new byte[n * n * 4]; var r = new Rng(5);
            var g = new double[n * n]; for (int i = 0; i < g.Length; i++) g[i] = r.Next();
            var pts = new List<double[]>(); const int cells = 40; for (int i = 0; i < cells * cells; i++) pts.Add(new[] { r.Next(), r.Next() });
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++)
                {
                    int i = y * n + x;
                    double fine = g[i] * 0.6 + (g[y * n + (x + 1) % n] + g[((y + 1) % n) * n + x] + g[y * n + (x + n - 1) % n] + g[((y + n - 1) % n) * n + x]) * 0.1;
                    double soft = Tile(x, y, n, 8, 1) * 0.42 + Tile(x, y, n, 16, 2) * 0.26 + Tile(x, y, n, 32, 3) * 0.17 + Tile(x, y, n, 64, 4) * 0.1 + Tile(x, y, n, 128, 5) * 0.05;
                    double broad = Tile(x, y, n, 3, 6) * 0.5 + Tile(x, y, n, 7, 7) * 0.3 + Tile(x, y, n, 19, 8) * 0.2;
                    double u = (double)x / n * cells, v = (double)y / n * cells, d1 = 9, d2 = 9; int cu = (int)u, cv = (int)v;
                    for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++)
                        {
                            var p = pts[((cv + b + cells) % cells) * cells + (cu + a + cells) % cells]; double dx = cu + a + p[0] - u, dy = cv + b + p[1] - v, q = Math.Sqrt(dx * dx + dy * dy);
                            if (q < d1) { d2 = d1; d1 = q; } else if (q < d2) d2 = q;
                        }
                    d[4 * i] = (byte)(255 * Math.Min(1, fine)); d[4 * i + 1] = (byte)(255 * Math.Max(0, Math.Min(1, (soft - 0.5) * 1.6 + 0.5))); d[4 * i + 2] = (byte)(255 * Math.Min(1, d2 - d1)); d[4 * i + 3] = (byte)(255 * Math.Max(0, Math.Min(1, (broad - 0.5) * 1.6 + 0.5)));
                }
            return d;
        }
        static double Tile(int x, int y, int n, int c, uint seed)
        {
            double u = (double)x / n * c, v = (double)y / n * c; int a = (int)u, b = (int)v; u -= a; v -= b; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
            double p = World.Hash(a % c, b % c, seed), q = World.Hash((a + 1) % c, b % c, seed), s = World.Hash(a % c, (b + 1) % c, seed), t = World.Hash((a + 1) % c, (b + 1) % c, seed);
            return p + (q - p) * u + (s - p) * v + (p - q - s + t) * u * v;
        }

        // The boards: 0 the banner with the track's name, 1-6 by the road, 7 a board's back, 8 and 9 arrows, 10-12 metres to the bend.
        public static byte[] Board(int which, string title)
        {
            using (var b = new Bitmap(BoardW, BoardH, PixelFormat.Format32bppArgb))
            using (var g = Graphics.FromImage(b))
            {
                g.SmoothingMode = SmoothingMode.AntiAlias; g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAlias;
                int w = BoardW, h = BoardH;
                Color cream = Color.FromArgb(0xF1, 0xE9, 0xD6), red = Color.FromArgb(0xC4, 0x27, 0x2C), navy = Color.FromArgb(0x22, 0x33, 0x4B), petrol = Color.FromArgb(0x1B, 0x52, 0x5B), ink = Color.FromArgb(0x20, 0x20, 0x24), gold = Color.FromArgb(0xD9, 0x9A, 0x2B);
                if (which == 0)
                {
                    g.Clear(Color.FromArgb(0xEE, 0xEC, 0xE6));
                    for (int x = 0; x < 6; x++) for (int y = 0; y < 8; y++) if ((x + y) % 2 == 0) { g.FillRectangle(new SolidBrush(ink), x * 16, y * 16, 16, 16); g.FillRectangle(new SolidBrush(ink), w - 16 - x * 16, y * 16, 16, 16); }
                    g.FillRectangle(new SolidBrush(red), 96, 0, w - 192, h);
                    Fit(g, string.IsNullOrEmpty(title) ? "START" : title.ToUpperInvariant(), new RectangleF(108, 8, w - 216, h - 16), Color.White);
                }
                else if (which <= 6)
                {
                    string[] t = { "", "ONE MORE LAP", "FRESH TYRES", "BRAKE LATER", "HOT COFFEE", "SPARE GEARBOX", "TURN AROUND" }; Color[] back = { ink, petrol, gold, red, cream, navy, Color.FromArgb(0x3F, 0x66, 0x40) };
                    g.Clear(back[which]);
                    for (int k = 0; k < 7; k++) g.FillPolygon(new SolidBrush(Color.FromArgb(46, which == 4 ? ink : Color.White)), new[] { new Point(-60 + k * 90, h), new Point(-20 + k * 90, h), new Point(40 + k * 90, 0), new Point(0 + k * 90, 0) });
                    Fit(g, t[which], new RectangleF(18, 10, w - 36, h - 20), which == 2 || which == 4 ? ink : cream);
                }
                else if (which == 7) g.Clear(Color.FromArgb(0x8E, 0x92, 0x96));
                else if (which <= 9)
                {
                    g.Clear(Color.White); bool left = which == 8;
                    for (int k = -1; k < 4; k++) { int x = k * 170 + 60; var p = new[] { new Point(x, 0), new Point(x + 74, 0), new Point(x + 150, h / 2), new Point(x + 74, h), new Point(x, h), new Point(x + 76, h / 2) }; if (left) for (int q = 0; q < p.Length; q++) p[q].X = w - p[q].X; g.FillPolygon(new SolidBrush(red), p); }
                    g.DrawRectangle(new Pen(ink, 6), 3, 3, w - 6, h - 6);
                }
                else if (which <= 12) { g.Clear(Color.White); g.DrawRectangle(new Pen(red, 16), 8, 8, w - 16, h - 16); Fit(g, (50 * (which - 9)).ToString(), new RectangleF(20, 12, w - 40, h - 24), ink); }
                else g.Clear(ink);
                var data = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb); var o = new byte[w * h * 4]; Marshal.Copy(data.Scan0, o, 0, o.Length); b.UnlockBits(data);
                for (int i = 0; i < o.Length; i += 4) { byte t = o[i]; o[i] = o[i + 2]; o[i + 2] = t; }
                return o;
            }
        }
        static void Fit(Graphics g, string t, RectangleF r, Color c)
        {
            using (var path = new GraphicsPath())
            using (var f = Family())
            {
                path.AddString(t, f, (int)FontStyle.Bold, 100, new PointF(0, 0), StringFormat.GenericTypographic);
                var b = path.GetBounds(); if (b.Width < 1) return;
                float sy = r.Height * 0.78f / b.Height, sx = Math.Min(sy, r.Width / b.Width);
                using (var m = new Matrix(sx, 0, 0, sy, r.X + (r.Width - b.Width * sx) / 2 - b.X * sx, r.Y + (r.Height - b.Height * sy) / 2 - b.Y * sy)) path.Transform(m);
                using (var br = new SolidBrush(c)) g.FillPath(br, path);
            }
        }
        static FontFamily Family() { foreach (var n in new[] { "Bahnschrift Condensed", "Bahnschrift", "Arial Narrow" }) { try { return new FontFamily(n); } catch { } } return new FontFamily(System.Drawing.Text.GenericFontFamilies.SansSerif); }
    }
}
