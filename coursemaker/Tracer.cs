// GT5 Course Maker: finds the track in a picture of a map: a screenshot, a photo of a sheet, a sketch. Several ways to tell the line
// from the rest are tried (darker or lighter than around it, each of the picture's main colours, the most colourful); of each, the large
// connected shapes are thinned to a line, and the line that looks most like a track wins: long, even in width, back at its start.
using System;
using System.Collections.Generic;
using System.Threading.Tasks;

namespace Gt5CourseMaker
{
    static class Tracer
    {
        public class Found { public List<double[]> Line = new List<double[]>(); public bool Closed; public double Score, Half; public string How = ""; internal bool[] Mask; internal int Gap; }

        // px: B G R A. cx, cy: the player pointed at the road there, or -1. Dots of the picture, y down.
        public static Found Trace(byte[] px, int w, int h, int cx, int cy)
        {
            var y = new float[w * h]; var u = new float[w * h]; var v = new float[w * h];
            for (int i = 0; i < w * h; i++) { double a = px[i * 4 + 3] / 255.0, b = px[i * 4] * a + 255 * (1 - a), g = px[i * 4 + 1] * a + 255 * (1 - a), r = px[i * 4 + 2] * a + 255 * (1 - a); y[i] = (float)(0.3 * r + 0.59 * g + 0.11 * b); u[i] = (float)((b - y[i]) * 0.9); v[i] = (float)((r - y[i]) * 1.1); }
            // a grainy picture (paper, a photo) is softened more
            var was = (float[])y.Clone(); Blur(y, w, h); double grain = 0; int seen = 0; for (int i = 0; i < y.Length; i += 7) { double q = Math.Abs(was[i] - y[i]); if (q < 40) { grain += q; seen++; } } grain /= Math.Max(1, seen); int more = grain > 5 ? 5 : grain > 3 ? 3 : grain > 1.5 ? 1 : 0;
            Blur(u, w, h); Blur(v, w, h); for (int k = 0; k < more; k++) { Blur(y, w, h); Blur(u, w, h); Blur(v, w, h); } Found best = null; var masks = new List<KeyValuePair<string, bool[]>>();
            if (cx >= 0)
            {
                double sy = 0, su = 0, sv = 0; int c = 0; for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) { int X = cx + a, Y = cy + b; if (X < 0 || Y < 0 || X >= w || Y >= h) continue; sy += y[Y * w + X]; su += u[Y * w + X]; sv += v[Y * w + X]; c++; } sy /= c; su /= c; sv /= c;
                foreach (double t in new[] { 24.0, 40, 62 }) { var m = new bool[w * h]; for (int i = 0; i < m.Length; i++) { double a = y[i] - sy, b = u[i] - su, d = v[i] - sv; m[i] = a * a * 0.7 + b * b + d * d < t * t; } masks.Add(new KeyValuePair<string, bool[]>("point", m)); }
            }
            else
            {
                // against what is around it
                var mean = Mean(y, w, h, Math.Max(w, h) / 9); var dark = new float[w * h]; var light = new float[w * h]; var chroma = new float[w * h]; for (int i = 0; i < y.Length; i++) { dark[i] = Math.Max(0, mean[i] - y[i]); light[i] = Math.Max(0, y[i] - mean[i]); chroma[i] = (float)Math.Sqrt(u[i] * u[i] + v[i] * v[i]); }
                double q; masks.Add(new KeyValuePair<string, bool[]>("dark", Over(dark, q = Otsu(dark)))); masks.Add(new KeyValuePair<string, bool[]>("light", Over(light, Otsu(light)))); masks.Add(new KeyValuePair<string, bool[]>("dark2", Over(dark, q * 0.6))); var mc = Mean(chroma, w, h, Math.Max(w, h) / 9); for (int i = 0; i < y.Length; i++) chroma[i] = Math.Max(0, chroma[i] - mc[i]); masks.Add(new KeyValuePair<string, bool[]>("colour", Over(chroma, Otsu(chroma))));
                Clusters(y, u, v, w, h, masks);
                // whatever isn't the background; and what lies between two lines (a road drawn as its two edges)
                var diff = Back(y, u, v, w, h); q = Otsu(diff); masks.Add(new KeyValuePair<string, bool[]>("other", Over(diff, Math.Max(q * 0.6, 14)))); foreach (int k in new[] { 0, 1, masks.Count - 1 }) { var m = masks[k].Value; var inv = new bool[m.Length]; for (int i = 0; i < m.Length; i++) inv[i] = !m[i]; masks.Add(new KeyValuePair<string, bool[]>("between" + k, inv)); }
            }
            var lone = new object(); int[] closes = { 0, 3, 7, 13 }; double[] less = { 1, 0.95, 0.88, 0.80 };
            Parallel.For(0, masks.Count * closes.Length, new ParallelOptions { MaxDegreeOfParallelism = Math.Max(1, Math.Min(6, Environment.ProcessorCount - 1)) }, delegate(int at)
            {
                var m = masks[at / closes.Length]; int c = at % closes.Length; bool between = m.Key.StartsWith("between"); if (between && c > 0) return; var f = Look(m.Value, w, h, closes[c], cx, cy, !between); if (f != null && between) f.Score *= 0.85; if (f == null) return; f.Score *= Ridge(y, u, v, w, h, f); f.How = m.Key + " " + closes[c]; f.Mask = between ? null : m.Value; f.Gap = closes[c]; f.Score *= less[c]; lock (lone) if (best == null || f.Score > best.Score || f.Score == best.Score && string.CompareOrdinal(f.How, best.How) < 0) best = f;
            });
            if (best != null && best.Mask != null) { Middle(best, w, h); best.Mask = null; } return best;
        }
        // The line drawn to the middle of what it follows: of a grainy road the thinned line cuts corners.
        static void Middle(Found f, int w, int h)
        {
            var m = f.Mask; double len = 0; int c = f.Line.Count; for (int i = f.Closed ? 0 : 1; i < c; i++) { var a = f.Line[(i + c - 1) % c]; var b = f.Line[i]; len += Math.Sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1])); } var x = new double[c]; var y = new double[c]; for (int i = 0; i < c; i++) { x[i] = f.Line[i][0]; y[i] = f.Line[i][1]; }
            int n = Math.Max(40, (int)(len / 3)); Stroke.Resample(ref x, ref y, f.Closed, n); n = x.Length; double reach = f.Half * 2 + 5, gap = Math.Max(3, f.Gap * 2 + 1); Func<double[], int, double> at = delegate(double[] v, int i) { return f.Closed ? v[((i % n) + n) % n] : v[Math.Max(0, Math.Min(n - 1, i))]; };
            for (int go = 0; go < 5; go++)
            {
                var off = new double[n]; var nx = new double[n]; var ny = new double[n]; for (int i = 0; i < n; i++)
                {
                    double dx = at(x, i + 2) - at(x, i - 2), dy = at(y, i + 2) - at(y, i - 2), l = Math.Max(1e-6, Math.Sqrt(dx * dx + dy * dy)); nx[i] = -dy / l; ny[i] = dx / l; double px = x[i], py = y[i], ux = nx[i], uy = ny[i]; Func<double, bool> set = delegate(double t) { int X = (int)Math.Round(px + ux * t), Y = (int)Math.Round(py + uy * t); return X >= 0 && Y >= 0 && X < w && Y < h && m[Y * w + X]; };
                    double s = double.NaN; for (double t = 0; t <= reach; t++) { if (set(t)) { s = t; break; } if (set(-t)) { s = -t; break; } } if (double.IsNaN(s)) continue; double hi = s, lo = s; for (double t = s; t - hi <= gap; t++) if (set(t)) hi = t; for (double t = s; lo - t <= gap; t--) if (set(t)) lo = t; if (hi - lo > f.Half * 5 + 6) continue; off[i] = (hi + lo) / 2;
                }
                var x2 = new double[n]; var y2 = new double[n]; for (int i = 0; i < n; i++) { double o = 0; for (int k = -3; k <= 3; k++) o += at(off, i + k) / 7; o = Math.Max(-reach, Math.Min(reach, o)); x2[i] = x[i] + nx[i] * o * 0.9; y2[i] = y[i] + ny[i] * o * 0.9; } for (int i = 0; i < n; i++) { x[i] = (at(x2, i - 1) + 2 * at(x2, i) + at(x2, i + 1)) / 4; y[i] = (at(y2, i - 1) + 2 * at(y2, i) + at(y2, i + 1)) / 4; } if (!f.Closed) { x[0] = x2[0]; y[0] = y2[0]; x[n - 1] = x2[n - 1]; y[n - 1] = y2[n - 1]; }
            }
            f.Line.Clear(); for (int i = 0; i < n; i++) f.Line.Add(new[] { x[i], y[i] });
        }
        // A line differs from both its sides in the same way; the edge of a sheet or of a wood lies between its two sides.
        static double Ridge(float[] y, float[] u, float[] v, int w, int h, Found f)
        {
            double sum = 0; int n = f.Line.Count, c = 0; for (int i = 6; i < n - 6; i += 5)
            {
                double dx = f.Line[i + 6][0] - f.Line[i - 6][0], dy = f.Line[i + 6][1] - f.Line[i - 6][1], l = Math.Sqrt(dx * dx + dy * dy), r = f.Half + 4.5; if (l < 2) continue; int m = (int)f.Line[i][1] * w + (int)f.Line[i][0], x1 = (int)(f.Line[i][0] - dy / l * r), y1 = (int)(f.Line[i][1] + dx / l * r), x2 = (int)(f.Line[i][0] + dy / l * r), y2 = (int)(f.Line[i][1] - dx / l * r); if (x1 < 0 || y1 < 0 || x2 < 0 || y2 < 0 || x1 >= w || x2 >= w || y1 >= h || y2 >= h) continue;
                int a = y1 * w + x1, b = y2 * w + x2; double ay = y[m] - y[a], au = u[m] - u[a], av = v[m] - v[a], by = y[m] - y[b], bu = u[m] - u[b], bv = v[m] - v[b], la = Math.Sqrt(ay * ay + au * au + av * av), lb = Math.Sqrt(by * by + bu * bu + bv * bv); c++; sum += la < 7 || lb < 7 ? 0.6 : ay * by + au * bu + av * bv > 0.25 * la * lb ? 1 : 0;
            }
            return c == 0 ? 0.5 : Math.Max(0.12, Math.Min(1, (sum / c - 0.25) / 0.35));
        }
        // How much of what is drawn along the line belongs to it: beside one edge of a road the other edge is left over.
        static double Share(bool[] mask, int w, int h, Found f)
        {
            var on = new bool[w * h]; int n = f.Line.Count; for (int i = 0; i < n; i++) { var a = f.Line[i]; var b = f.Line[(i + 1) % n]; if (i == n - 1 && !f.Closed) b = a; double l = Math.Max(1, Math.Max(Math.Abs(a[0] - b[0]), Math.Abs(a[1] - b[1]))); for (double t = 0; t < l; t++) { int x = (int)Math.Round(a[0] + (b[0] - a[0]) * t / l), y = (int)Math.Round(a[1] + (b[1] - a[1]) * t / l); if (x >= 0 && y >= 0 && x < w && y < h) on[y * w + x] = true; } }
            var d = Depth(on, w, h, false); double mine = 0, left = 0, r = f.Half + 2.5; for (int i = 0; i < d.Length; i++) if (mask[i]) { if (d[i] <= r) mine++; else if (d[i] <= r + 30) left++; } return mine / Math.Max(1, mine + left);
        }

        static void Blur(float[] a, int w, int h)
        {
            var o = (float[])a.Clone(); for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) { int i = y * w + x; a[i] = (o[i] * 4 + (o[i - 1] + o[i + 1] + o[i - w] + o[i + w]) * 2 + o[i - w - 1] + o[i - w + 1] + o[i + w - 1] + o[i + w + 1]) / 16; }
        }
        static float[] Mean(float[] a, int w, int h, int r)
        {
            var s = new double[(w + 1) * (h + 1)]; for (int y = 0; y < h; y++) { double row = 0; for (int x = 0; x < w; x++) { row += a[y * w + x]; s[(y + 1) * (w + 1) + x + 1] = s[y * (w + 1) + x + 1] + row; } } var o = new float[w * h];
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int x0 = Math.Max(0, x - r), x1 = Math.Min(w, x + r + 1), y0 = Math.Max(0, y - r), y1 = Math.Min(h, y + r + 1); o[y * w + x] = (float)((s[y1 * (w + 1) + x1] - s[y0 * (w + 1) + x1] - s[y1 * (w + 1) + x0] + s[y0 * (w + 1) + x0]) / ((x1 - x0) * (y1 - y0))); } return o;
        }
        static double Otsu(float[] a)
        {
            var n = new double[256]; foreach (float v in a) n[Math.Max(0, Math.Min(255, (int)v))]++; double all = a.Length, sum = 0; for (int i = 0; i < 256; i++) sum += i * n[i]; double wb = 0, sb = 0, best = -1, at = 20; for (int i = 0; i < 255; i++) { wb += n[i]; if (wb == 0) continue; double wf = all - wb; if (wf <= 0) break; sb += i * n[i]; double d = sb / wb - (sum - sb) / wf, v = wb * wf * d * d; if (v > best) { best = v; at = i; } } return Math.Max(9, at);
        }
        static bool[] Over(float[] a, double t) { var m = new bool[a.Length]; for (int i = 0; i < m.Length; i++) m[i] = a[i] > t; return m; }
        // How far each dot is from the background: the colour most dots near the picture's edge have.
        static float[] Back(float[] y, float[] u, float[] v, int w, int h)
        {
            var n = new Dictionary<int, int>(); int most = 0, at = 0; for (int i = 0; i < y.Length; i += 3) { int X = i % w, Y = i / w; if (X > w / 8 && X < w - w / 8 && Y > h / 8 && Y < h - h / 8) continue; int k = (int)(y[i] / 12) * 10000 + (int)((u[i] + 260) / 12) * 100 + (int)((v[i] + 260) / 12), c; n.TryGetValue(k, out c); n[k] = ++c; if (c > most) { most = c; at = i; } }
            double by = 0, bu = 0, bv = 0; int s = 0; for (int i = 0; i < y.Length; i += 3) if (Dist(new double[] { y[at], u[at], v[at] }, y[i], u[i], v[i]) < 200) { by += y[i]; bu += u[i]; bv += v[i]; s++; } if (s > 0) { by /= s; bu /= s; bv /= s; } var b = new[] { by, bu, bv }; var o = new float[y.Length]; for (int i = 0; i < o.Length; i++) o[i] = (float)Math.Min(255, Math.Sqrt(Dist(b, y[i], u[i], v[i]))); return o;
        }
        // The picture's main colours, one mask each.
        static void Clusters(float[] y, float[] u, float[] v, int w, int h, List<KeyValuePair<string, bool[]>> masks)
        {
            const int K = 7; var r = new Rng(5); var c = new double[K][]; int n = y.Length, step = Math.Max(1, n / 9000); var s = new List<int>(); for (int i = 0; i < n; i += step) s.Add(i); c[0] = new double[] { y[s[0]], u[s[0]], v[s[0]] };
            for (int k = 1; k < K; k++) { double far = -1; int at = 0; for (int j = 0; j < s.Count; j += 3) { double d = 1e18; for (int q = 0; q < k; q++) d = Math.Min(d, Dist(c[q], y[s[j]], u[s[j]], v[s[j]])); d *= 0.6 + 0.4 * r.Next(); if (d > far) { far = d; at = s[j]; } } c[k] = new double[] { y[at], u[at], v[at] }; }
            for (int go = 0; go < 9; go++) { var sum = new double[K, 4]; foreach (int i in s) { int b = Near(c, y[i], u[i], v[i]); sum[b, 0] += y[i]; sum[b, 1] += u[i]; sum[b, 2] += v[i]; sum[b, 3]++; } for (int k = 0; k < K; k++) if (sum[k, 3] > 0) for (int q = 0; q < 3; q++) c[k][q] = sum[k, q] / sum[k, 3]; }
            var of = new byte[n]; var count = new int[K]; for (int i = 0; i < n; i++) { int b = Near(c, y[i], u[i], v[i]); of[i] = (byte)b; count[b]++; } for (int k = 0; k < K; k++) if (count[k] > n * 0.002 && count[k] < n * 0.45) { var m = new bool[n]; for (int i = 0; i < n; i++) m[i] = of[i] == k; masks.Add(new KeyValuePair<string, bool[]>("tone" + k, m)); }
        }
        static double Dist(double[] c, double y, double u, double v) { return (c[0] - y) * (c[0] - y) * 0.7 + (c[1] - u) * (c[1] - u) + (c[2] - v) * (c[2] - v); }
        static int Near(double[][] c, double y, double u, double v) { int b = 0; double d = 1e18; for (int k = 0; k < c.Length; k++) { double q = Dist(c[k], y, u, v); if (q < d) { d = q; b = k; } } return b; }

        // How far each dot is from one that isn't set (3-4 chamfer, in dots).
        static float[] Depth(bool[] m, int w, int h, bool set)
        {
            var d = new float[w * h]; for (int i = 0; i < d.Length; i++) d[i] = m[i] == set ? 1e6f : 0; const float A = 1, B = 1.36f;
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int i = y * w + x; float q = d[i]; if (q == 0) continue; if (x > 0) q = Math.Min(q, d[i - 1] + A); if (y > 0) { q = Math.Min(q, d[i - w] + A); if (x > 0) q = Math.Min(q, d[i - w - 1] + B); if (x < w - 1) q = Math.Min(q, d[i - w + 1] + B); } d[i] = q; }
            for (int y = h - 1; y >= 0; y--) for (int x = w - 1; x >= 0; x--) { int i = y * w + x; float q = d[i]; if (q == 0) continue; if (x < w - 1) q = Math.Min(q, d[i + 1] + A); if (y < h - 1) { q = Math.Min(q, d[i + w] + A); if (x < w - 1) q = Math.Min(q, d[i + w + 1] + B); if (x > 0) q = Math.Min(q, d[i + w - 1] + B); } d[i] = q; } return d;
        }

        // The best line in the large shapes of a mask.
        static Found Look(bool[] mask, int w, int h, int close, int cx, int cy, bool share)
        {
            var raw = mask;
            if (close > 0) { var d = Depth(mask, w, h, false); var big = new bool[w * h]; for (int i = 0; i < big.Length; i++) big[i] = d[i] <= close; var e = Depth(big, w, h, true); mask = new bool[w * h]; for (int i = 0; i < big.Length; i++) mask[i] = e[i] > close; }
            var label = new int[w * h]; var parts = new List<int[]>(); var stack = new Stack<int>();
            for (int s = 0; s < mask.Length; s++)
            {
                if (!mask[s] || label[s] != 0) continue; int id = parts.Count + 1, n = 0, x0 = w, x1 = 0, y0 = h, y1 = 0; label[s] = id; stack.Push(s);
                while (stack.Count > 0) { int i = stack.Pop(), x = i % w, y = i / w; n++; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) { int X = x + a, Y = y + b; if (X < 0 || Y < 0 || X >= w || Y >= h) continue; int j = Y * w + X; if (mask[j] && label[j] == 0) { label[j] = id; stack.Push(j); } } }
                parts.Add(new[] { id, n, x0, y0, x1, y1 });
            }
            int want = -1; if (cx >= 0) { double near = 1e9; for (int i = 0; i < label.Length; i++) if (label[i] != 0 && parts[label[i] - 1][1] > 60) { double dx = i % w - cx, dy = i / w - cy, q = dx * dx + dy * dy; if (q < near) { near = q; want = label[i]; } } if (near > 400) return null; }
            parts.Sort(delegate(int[] a, int[] b) { return ((b[4] - b[2]) + (b[5] - b[3])).CompareTo((a[4] - a[2]) + (a[5] - a[3])); }); Found best = null; int tried = 0; double diag = Math.Sqrt(w * w + h * h);
            foreach (var p in parts) { if (want >= 0 && p[0] != want) continue; double size = Math.Sqrt((p[4] - p[2]) * (double)(p[4] - p[2]) + (p[5] - p[3]) * (double)(p[5] - p[3])); if (want < 0 && (size < diag * 0.24 || tried >= 4)) break; tried++; var f = One(label, p, w, h, size); if (f == null) continue; double wide = (p[4] - p[2] + 1.0) / w, tall = (p[5] - p[3] + 1.0) / h; f.Score *= Math.Min(1, size / (diag * 0.5)); if (wide > 0.97 && tall > 0.97) f.Score *= 0.25; else if (wide > 0.97 || tall > 0.97) f.Score *= 0.6; if (share && (best == null || f.Score > best.Score)) f.Score *= Math.Pow(Share(raw, w, h, f), 1.4); if (best == null || f.Score > best.Score) best = f; } return best;
        }

        static Found One(int[] label, int[] p, int W, int H, double size)
        {
            int w = p[4] - p[2] + 5, h = p[5] - p[3] + 5; var m = new bool[w * h]; for (int y = p[3]; y <= p[5]; y++) for (int x = p[2]; x <= p[4]; x++) if (label[y * W + x] == p[0]) m[(y - p[3] + 2) * w + x - p[2] + 2] = true;
            var d = Depth(m, w, h, true); double most = 0; foreach (float q in d) most = Math.Max(most, q); if (most > size * 0.10) return null;                   // a patch, not a line
            Holes(m, w, h, Math.Max(40, (int)(most * most * 5))); Thin(m, w, h); d = null; var depth = Depth(Fill(label, p, W, w, h), w, h, true);
            var thin = (bool[])m.Clone(); int all = 0; foreach (bool q in m) if (q) all++; if (all < 40) return null; var net = new Net(m, w, h, Math.Max(4, most * 2.4)); bool closed; double half = 0; var line = net.Best(out closed); if (line == null || line.Count < 40) return null;
            Tips(line, thin, depth, w, most); all = Math.Max(all, line.Count);
            var wd = new List<double>(); foreach (int i in line) { wd.Add(depth[i]); half += depth[i]; } half /= line.Count; double var2 = 0; foreach (double q in wd) var2 += (q - half) * (q - half); double cv = Math.Sqrt(var2 / wd.Count) / Math.Max(0.8, half); if (half < 1.6) cv *= 0.5;
            double cover = Math.Min(1, line.Count / (double)all), box = 2.0 * (w + h - 8); var f = new Found { Closed = closed, Half = half, Score = Math.Pow(cover, 0.8) * Math.Exp(-cv * 0.9) * Math.Exp(-half / size * 9) * (closed ? 1 : 0.55) * Math.Min(1, line.Count / (box * 0.55)) };
            int n = line.Count, r = Math.Max(2, (int)Math.Round(half * 0.8)); for (int i = 0; i < n; i++) { double x = 0, y = 0; int c = 0; for (int k = -r; k <= r; k++) { int j = i + k; if (closed) j = ((j % n) + n) % n; else if (j < 0 || j >= n) continue; x += line[j] % w; y += line[j] / w; c++; } f.Line.Add(new[] { x / c + p[2] - 2, y / c + p[3] - 2 }); } return f;
        }
        // A hairpin so tight that its two sides are one blob is a dead end in the thinned lines, wider than the road: the road goes there and back.
        static void Tips(List<int> line, bool[] thin, float[] depth, int w, double most)
        {
            double half = 0; foreach (int i in line) half += depth[i]; half /= line.Count; var on = new HashSet<int>(line); var seen = new HashSet<int>(line); int[] near = { 1, -1, w, -w, w + 1, w - 1, -w + 1, -w - 1 };
            for (int at = 0; at < line.Count; at++) foreach (int d in near)
                {
                    int s = line[at] + d; if (!thin[s] || seen.Contains(s)) continue; var from = new Dictionary<int, int>(); from[s] = -1; var q = new Queue<int>(); q.Enqueue(s); seen.Add(s); int last = s; bool ends = true; while (q.Count > 0) { int i = q.Dequeue(); last = i; foreach (int e in near) { int j = i + e; if (thin[j] && seen.Add(j)) { from[j] = i; q.Enqueue(j); } } if (from.Count > 400) { ends = false; break; } }
                    if (!ends) continue; var way = new List<int>(); double wide = 0; for (int i = last; i >= 0; i = from[i]) { way.Add(i); wide += depth[i]; } wide /= way.Count; if (way.Count < half * 3 + 5 || wide < half * 1.32) continue; way.Reverse(); var back = new List<int>(way); back.Reverse(); way.AddRange(back); line.InsertRange(at + 1, way); at += way.Count; break;
                }
        }
        static bool[] Fill(int[] label, int[] p, int W, int w, int h) { var m = new bool[w * h]; for (int y = p[3]; y <= p[5]; y++) for (int x = p[2]; x <= p[4]; x++) if (label[y * W + x] == p[0]) m[(y - p[3] + 2) * w + x - p[2] + 2] = true; return m; }
        // Small holes (dashes down the middle, specks) are filled, or the thin line would run round each.
        static void Holes(bool[] m, int w, int h, int least)
        {
            var seen = new bool[w * h]; var stack = new Stack<int>(); var part = new List<int>(); for (int s = 0; s < m.Length; s++) { if (m[s] || seen[s]) continue; part.Clear(); bool outside = s == 0; seen[s] = true; stack.Push(s); while (stack.Count > 0) { int i = stack.Pop(), x = i % w, y = i / w; part.Add(i); if (x > 0 && !m[i - 1] && !seen[i - 1]) { seen[i - 1] = true; stack.Push(i - 1); } if (x < w - 1 && !m[i + 1] && !seen[i + 1]) { seen[i + 1] = true; stack.Push(i + 1); } if (y > 0 && !m[i - w] && !seen[i - w]) { seen[i - w] = true; stack.Push(i - w); } if (y < h - 1 && !m[i + w] && !seen[i + w]) { seen[i + w] = true; stack.Push(i + w); } } if (!outside && part.Count < least) foreach (int i in part) m[i] = true; }
        }
        // Zhang and Suen's thinning, on the dots that are left only.
        static void Thin(bool[] m, int w, int h)
        {
            var on = new List<int>(); for (int i = 0; i < m.Length; i++) if (m[i]) on.Add(i); var gone = new List<int>(); bool any = true; while (any)
            {
                any = false; for (int pass = 0; pass < 2; pass++)
                {
                    gone.Clear(); foreach (int i in on) { if (!m[i]) continue; int a = m[i - w] ? 1 : 0, b = m[i - w + 1] ? 1 : 0, c = m[i + 1] ? 1 : 0, d = m[i + w + 1] ? 1 : 0, e = m[i + w] ? 1 : 0, f = m[i + w - 1] ? 1 : 0, g = m[i - 1] ? 1 : 0, q = m[i - w - 1] ? 1 : 0; int n = a + b + c + d + e + f + g + q; if (n < 2 || n > 6) continue; int t = (a == 0 && b == 1 ? 1 : 0) + (b == 0 && c == 1 ? 1 : 0) + (c == 0 && d == 1 ? 1 : 0) + (d == 0 && e == 1 ? 1 : 0) + (e == 0 && f == 1 ? 1 : 0) + (f == 0 && g == 1 ? 1 : 0) + (g == 0 && q == 1 ? 1 : 0) + (q == 0 && a == 1 ? 1 : 0); if (t != 1) continue; if (pass == 0 ? a * c * e != 0 || c * e * g != 0 : a * c * g != 0 || a * e * g != 0) continue; gone.Add(i); }
                    foreach (int i in gone) m[i] = false; if (gone.Count > 0) any = true;
                }
                on.RemoveAll(delegate(int i) { return !m[i]; });
            }
            // corners of the stairs, so every dot of a line has two neighbours
            foreach (int i in on) { if (!m[i]) continue; bool a = m[i - w], c = m[i + 1], e = m[i + w], g = m[i - 1]; int n = 0; for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) if ((x != 0 || y != 0) && m[i + y * w + x]) n++; if (n == 2 && (a && c || c && e || e && g || g && a)) m[i] = false; }
        }

        // The thin lines as a net of crossings and ways between them.
        class Net
        {
            class Way { public List<int> Dots = new List<int>(); public int A = -1, B = -1; }
            readonly bool[] m; readonly int w, h; readonly List<Way> ways = new List<Way>();
            readonly double least; public Net(bool[] map, int W, int H, double shortest) { m = map; w = W; h = H; least = shortest; }
            int[] Around(int i) { var l = new List<int>(8); for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) { int j = i + y * w + x; if (j != i && m[j]) l.Add(j); } return l.ToArray(); }
            public List<int> Best(out bool closed)
            {
                var first = (bool[])m.Clone(); Prune(); int left = 0; foreach (bool q in m) if (q) left++; if (left < 40) { closed = false; Array.Copy(first, m, m.Length); return Longest(); } closed = true; Split(); if (crossings.Count > 0) Contract(); var best = Round(); if (best == null || best.Count < 40) { closed = false; Array.Copy(first, m, m.Length); return Longest(); }
                // a small loop on a long open line (a letter by the road): the line is the track
                Array.Copy(first, m, m.Length); var open = Longest(); if (open != null && open.Count > best.Count * 1.7) { closed = false; return open; } return best;
            }
            void Prune() { var q = new Queue<int>(); for (int i = 0; i < m.Length; i++) if (m[i] && Around(i).Length <= 1) q.Enqueue(i); while (q.Count > 0) { int i = q.Dequeue(); if (!m[i]) continue; var a = Around(i); if (a.Length > 1 && !Corner(a)) continue; m[i] = false; foreach (int j in a) q.Enqueue(j); } }
            bool Corner(int[] a) { if (a.Length != 2) return false; int dx = Math.Abs(a[0] % w - a[1] % w), dy = Math.Abs(a[0] / w - a[1] / w); return dx <= 1 && dy <= 1; }           // its two neighbours touch each other: no way goes through it
            // The two dots farthest apart along the lines.
            List<int> Longest()
            {
                int s = -1, most = 0; var seen = new bool[m.Length]; for (int i = 0; i < m.Length; i++) if (m[i] && !seen[i]) { int n = 0; var q = new Queue<int>(); q.Enqueue(i); seen[i] = true; while (q.Count > 0) { int k = q.Dequeue(); n++; foreach (int j in Around(k)) if (!seen[j]) { seen[j] = true; q.Enqueue(j); } } if (n > most) { most = n; s = i; } } if (s < 0) return null; int[] from; int a = Far(s, out from), b = Far(a, out from); var l = new List<int>(); for (int i = b; i >= 0; i = from[i]) { l.Add(i); if (i == a) break; } return l;
            }
            int Far(int s, out int[] from) { from = new int[m.Length]; for (int i = 0; i < from.Length; i++) from[i] = -2; from[s] = -1; var q = new Queue<int>(); q.Enqueue(s); int last = s; while (q.Count > 0) { int k = q.Dequeue(); last = k; foreach (int j in Around(k)) if (from[j] == -2) { from[j] = k; q.Enqueue(j); } } return last; }

            readonly List<List<int>> crossings = new List<List<int>>();
            void Split()
            {
                var node = new int[m.Length]; for (int i = 0; i < node.Length; i++) node[i] = -1; for (int i = 0; i < m.Length; i++) { if (!m[i] || node[i] >= 0 || Around(i).Length < 3) continue; int id = crossings.Count; var l = new List<int>(); var st = new Stack<int>(); st.Push(i); node[i] = id; while (st.Count > 0) { int k = st.Pop(); l.Add(k); foreach (int j in Around(k)) if (node[j] < 0 && Around(j).Length >= 3) { node[j] = id; st.Push(j); } } crossings.Add(l); }
                var used = new bool[m.Length]; for (int c = 0; c < crossings.Count; c++) foreach (int s in crossings[c]) foreach (int j in Around(s))
                        {
                            if (node[j] >= 0) { continue; } if (used[j]) continue; var way = new Way { A = c }; int before = s, at = j; while (true) { used[at] = true; way.Dots.Add(at); int next = -1, end = -1; foreach (int k in Around(at)) { if (k == before || used[k]) continue; if (node[k] >= 0) { if (node[k] != c || way.Dots.Count > 2) end = node[k]; } else next = k; } if (end >= 0) { way.B = end; break; } if (next < 0) break; before = at; at = next; } if (way.B >= 0) ways.Add(way);
                        }
                if (crossings.Count == 0) { int s = -1; for (int i = 0; i < m.Length && s < 0; i++) if (m[i]) s = i; if (s < 0) return; var way = new Way { A = 0, B = 0 }; int at = s; while (at >= 0) { used[at] = true; way.Dots.Add(at); int next = -1; foreach (int k in Around(at)) if (!used[k]) { next = k; if (Math.Abs(k - at) == 1 || Math.Abs(k - at) == w) break; } at = next; } ways.Add(way); }
            }
            // Two crossings that lie closer together than the road is wide are one: thinning makes two of a slanting crossing.
            void Contract()
            {
                for (bool any = true; any; ) { any = false; for (int i = 0; i < ways.Count; i++) { var y = ways[i]; if (y.Dots.Count >= least || y.A != y.B && Apart(y.A, y.B) > least * 1.5) continue; ways.RemoveAt(i); any = true; if (y.A != y.B) { crossings[y.A].AddRange(crossings[y.B]); foreach (var o in ways) { if (o.A == y.B) o.A = y.A; if (o.B == y.B) o.B = y.A; } } break; } }
            }
            // How large the two crossings would be as one.
            double Apart(int a, int b) { int x0 = int.MaxValue, x1 = 0, y0 = int.MaxValue, y1 = 0; foreach (var l in new[] { crossings[a], crossings[b] }) foreach (int i in l) { x0 = Math.Min(x0, i % w); x1 = Math.Max(x1, i % w); y0 = Math.Min(y0, i / w); y1 = Math.Max(y1, i / w); } return Math.Max(x1 - x0, y1 - y0); }
            double[] Toward(Way y, bool atA) { var d = y.Dots; int n = d.Count, k = Math.Min(n - 1, 14); if (n < 2) return new[] { 0.0, 0 }; int a = atA ? d[0] : d[n - 1], b = atA ? d[k] : d[n - 1 - k]; double x = b % w - a % w, q = b / w - a / w, l = Math.Max(1e-6, Math.Sqrt(x * x + q * q)); return new[] { x / l, q / l }; }
            double Mid(int c, int k) { double s = 0; foreach (int i in crossings[c]) s += k == 0 ? i % w : i / w; return s / crossings[c].Count; }
            // The way round that goes straight on at every crossing (a track that crosses itself, a pit lane beside it), or the longest without a crossing twice.
            List<int> Round()
            {
                if (ways.Count == 0) return null; if (ways.Count == 1 && crossings.Count == 0) return ways[0].Dots; List<int> best = null; double top = 0; int steps = 0;
                for (int s = 0; s < ways.Count && s < 60; s++) for (int dir = 0; dir < 2; dir++)
                    {
                        var seen = new Dictionary<int, int>(); var path = new List<int>(); int at = s * 2 + dir; double turn = 0; while (!seen.ContainsKey(at) && path.Count < 400)
                        {
                            seen[at] = path.Count; path.Add(at); var y = ways[at / 2]; bool toB = at % 2 == 0; int c = toB ? y.B : y.A; var into = Toward(y, !toB); int next = -1; double most = -9; for (int k = 0; k < ways.Count; k++) for (int q = 0; q < 2; q++) { var o = ways[k]; int start = q == 0 ? o.A : o.B; if (start != c || k == at / 2 && q == (toB ? 1 : 0)) continue; var go = Toward(o, q == 0); double straight = -(into[0] * go[0] + into[1] * go[1]); if (straight > most) { most = straight; next = k * 2 + q; } } if (next < 0) break; turn += 1 - most; at = next;
                        }
                        if (!seen.ContainsKey(at)) continue; int from = seen[at]; var used = new HashSet<int>(); double len = 0; bool twice = false; for (int i = from; i < path.Count; i++) { if (!used.Add(path[i] / 2)) twice = true; else len += ways[path[i] / 2].Dots.Count; } if (twice) continue; double score = len - 12 * turn; if (score > top) { top = score; best = Join(path.GetRange(from, path.Count - from)); }
                    }
                // the longest loop that meets no crossing twice
                for (int s = 0; s < ways.Count && s < 40; s++) { var on = new HashSet<int>(); var path = new List<int> { s * 2 }; if (ways[s].A == ways[s].B) { if (ways[s].Dots.Count * 0.92 > top) { top = ways[s].Dots.Count * 0.92; best = Join(path); } continue; } on.Add(ways[s].A); on.Add(ways[s].B); Deeper(path, on, ways[s].B, ways[s].A, ways[s].Dots.Count, ref top, ref best, ref steps); } return best;
            }
            void Deeper(List<int> path, HashSet<int> on, int at, int home, double len, ref double top, ref List<int> best, ref int steps)
            {
                if (++steps > 60000) return; for (int k = 0; k < ways.Count; k++) { var y = ways[k]; if (y.A != at && y.B != at || y.A == y.B) continue; bool has = false; foreach (int p in path) if (p / 2 == k) has = true; if (has) continue; int to = y.A == at ? y.B : y.A; int way = k * 2 + (y.A == at ? 0 : 1); if (to == home) { double l = (len + y.Dots.Count) * 0.92; if (l > top) { path.Add(way); top = l; best = Join(path); path.RemoveAt(path.Count - 1); } continue; } if (on.Contains(to)) continue; on.Add(to); path.Add(way); Deeper(path, on, to, home, len + y.Dots.Count, ref top, ref best, ref steps); path.RemoveAt(path.Count - 1); on.Remove(to); }
            }
            List<int> Join(List<int> path) { var l = new List<int>(); foreach (int p in path) { var d = ways[p / 2].Dots; if (p % 2 == 0) l.AddRange(d); else for (int i = d.Count - 1; i >= 0; i--) l.Add(d[i]); int c = p % 2 == 0 ? ways[p / 2].B : ways[p / 2].A; if (crossings.Count > 0) l.Add((int)Math.Round(Mid(c, 1)) * w + (int)Math.Round(Mid(c, 0))); } return l; }
        }
    }
}
