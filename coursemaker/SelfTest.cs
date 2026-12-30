// GT5 Course Maker: the checks behind --selftest: plain text, one line each.
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Threading;

namespace Gt5CourseMaker
{
    static class SelfTest
    {
        public static bool WriteToo; public static string Only;
        static StringBuilder o; static int fails;
        static void Line(string what, bool ok) { if (!ok) fails++; o.Append(ok ? "ok    " : "FAIL  ").Append(what).Append("\r\n"); }
        static void Info(string what) { o.Append("info  ").Append(what).Append("\r\n"); }
        static bool Same(byte[] a, byte[] b) { if (a.Length != b.Length) return false; for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false; return true; }

        public static string Run()
        {
            o = new StringBuilder(); fails = 0; var inv = System.Globalization.CultureInfo.InvariantCulture; int seen = 0; if (Only == "land") { Lands(); return o.ToString(); }
            foreach (var f in GameStore.Folders())
                foreach (var t in GameStore.Tracks(f))
                {
                    seen++; string name = f.TitleId + "/" + t.Name;
                    try
                    {
                        string diff = PwyFormat.RoundTrip(t.Pwy); Line(name + ": read and written back byte for byte" + (diff == null ? "" : " (" + diff + ")"), diff == null);
                        var p = PwyFormat.Read(t.Pwy); var st = TrackStats.Of(p.Road);
                        Info(string.Format(inv, "{0}: \"{1}\", {2} rows, {3} segments, {4} zones; {5:0.0} m, {6} corners, {7:0.0} m high, scenery {8:x}", name, p.Title, p.Road.N, p.Road.Segments.Count, p.Road.Zones.Count, st.Length, st.Corners, st.HeightDiff, p.Road.TemplateCode));
                        string j = p.ToJson(st); var p2 = TrackProject.FromJson(j);
                        Line(name + ": the game file made from its project file is the same", Same(PwyFormat.BuildPlain(p), PwyFormat.BuildPlain(p2)));
                        Line(name + ": the road for the running game reads back the same", Same(PwyFormat.Payload(p), PwyFormat.Payload(PwyFormat.FromPayload(PwyFormat.Payload(p)))));
                        var d = new Doc(); d.Open(p, null); var under = Land.Of(p.Road.TemplateCode); Line(name + ": opened, its road is " + (d.Laid ? "laid on the land" : "untouched") + (under == null ? "" : string.Format(inv, " ({0:0} % of it was far off the ground)", under.Wrong(p.Road) * 100)), (d.Laid || ReferenceEquals(d.R, p.Road)) && d.S != null);
                        double off = Off(p.Road, d.L); Line(string.Format(inv, "{0}: its corners found, at most {1:0.0} m beside the road", name, off), off < 12 || Short(p.Road));
                        int moved = 0, node = d.S.Nodes[d.S.Nodes.Count / 2].Id; double was = d.R.Length;
                        for (int k = 0; k < 6; k++) { double a = k; if (d.Reshape(delegate(Shape c) { var n = c.Find(node); n.X += 25 * Math.Cos(a); n.Y += 25 * Math.Sin(a); }, node, true, null)) moved++; }
                        Line(string.Format(inv, "{0}: reshaped {1} of 6 times, {2:0} m long before, {3:0} m after, the game's rules hold", name, moved, was, d.R.Length), moved > 0 && RoadEdit.Check(d.R).Count == 0);
                        while (d.CanUndo) d.Undo(); Line(name + ": all of it undone gives the first road back", ReferenceEquals(d.R, p.Road));
                        string zip = Path.Combine(Path.GetTempPath(), "gt5cm-selftest-" + Guid.NewGuid().ToString("N") + ".zip");
                        try { TrackZip.Write(zip, p); Line(name + ": the shared zip holds the same track", Same(PwyFormat.BuildPlain(TrackZip.Read(zip)), PwyFormat.BuildPlain(p))); } finally { try { File.Delete(zip); } catch { } }
                    }
                    catch (Exception ex) { Line(name + ": " + ex.GetType().Name + " " + ex.Message, false); }
                }
            if (seen == 0) Info("no game tracks found (start with --game <GT5 folder>)");
            if (WriteToo) WriteTests();
            foreach (string l in new[] { "de", "es", "fr", "it", "pt-br", "ru", "zh" }) { string bad = S.Faults(l); Line("language " + l + bad, bad == ""); } Files(); Made(inv); Traced();
            string roads = RoadTest.Run(200, o); Line("200 lines drawn by hand became roads the game can build" + (roads == null ? "" : ": " + roads), roads == null);
            Window(); SaveChecks(); o.Append(fails == 0 ? "\r\nall ok\r\n" : "\r\n" + fails + " failed\r\n"); return o.ToString();
        }
        // A track made by hand whose first straight is shorter than the editor's rule: the editor makes it longer at the first change.
        static bool Short(StoredRoad r) { var c = r.Cumulative(); foreach (var g in r.Segments) if (g.Radius == 0 && c[g.Start] <= r.StartDistance && c[Math.Min(r.N, g.Start + g.Points) - 1] >= r.StartDistance) return c[Math.Min(r.N, g.Start + g.Points) - 1] - c[g.Start] < 300; return true; }
        static double Off(StoredRoad r, Lap l) { double m = 0; for (int i = 0; i < r.N; i += 3) { double off; l.Nearest(r.Rows[i][6], -r.Rows[i][8], out off); m = Math.Max(m, Math.Abs(off)); } return m; }

        // Projects without a road (from before roads were drawn here), circuits and the dice.
        static void Files()
        {
            var pp = TrackProject.NewDefault(12345); pp.Title = "Test \"quotes\" \\ and \u00e9"; pp.Circuit = false; pp.Weather = 2; pp.StartMinutes = 17 * 60 + 45;
            string a1 = pp.ToJson(null), a2 = TrackProject.FromJson(a1).ToJson(null); Line("project file: written and read back unchanged", a1 == a2); Line("project file: the time of day survives", TrackProject.FromJson(a1).StartMinutes == 17 * 60 + 45);
            int bad = 0; for (uint i = 0; i < 40; i++) { try { var q = TrackProject.NewDefault(900 + i); q.Circuit = i % 4 != 0; q.LengthType = (int)(i % 3); var d = new Doc(); d.Open(q, null); if (!d.Has || RoadEdit.Check(d.R).Count > 0) bad++; } catch { bad++; } }
            Line("project files of older versions: 40 opened as roads, " + bad + " failed", bad == 0);
        }
        // Maps of the circuits, drawn in four ways, are traced and become roads again.
        static void Traced()
        {
            const int W = 720, H = 480; int found = 0, roads = 0, all = 0; double worst = 0; var r = new Rng(9);
            foreach (var c in RealCircuits.All()) for (int way = 0; way < 4; way++)
                {
                    all++; double off, x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9, x, y, tx, ty, k; var lap = new Lap(RealCircuits.ToShape(c, out off)); var p = new List<double[]>(); for (double s = 0; s < lap.Length; s += 6) { lap.At(s, out x, out y, out tx, out ty, out k); p.Add(new[] { x, -y }); x0 = Math.Min(x0, x); x1 = Math.Max(x1, x); y0 = Math.Min(y0, -y); y1 = Math.Max(y1, -y); }
                    double z = 390 / Math.Max((x1 - x0) / 1.4, y1 - y0); var g = new System.Windows.Media.StreamGeometry(); using (var q = g.Open()) for (int i = 0; i < p.Count; i++) { p[i][0] = W / 2 + (p[i][0] - (x0 + x1) / 2) * z; p[i][1] = H / 2 + (p[i][1] - (y0 + y1) / 2) * z; var at = new System.Windows.Point(p[i][0], p[i][1]); if (i == 0) q.BeginFigure(at, false, true); else q.LineTo(at, true, true); }
                    var v = new System.Windows.Media.DrawingVisual(); using (var d = v.RenderOpen()) { var rect = new System.Windows.Rect(0, 0, W, H); d.DrawRectangle(way == 1 ? Ui.Paper : way == 2 ? Ui.Petrol : System.Windows.Media.Brushes.White, null, rect); if (way == 0) d.DrawGeometry(null, Ui.Line2(System.Windows.Media.Colors.Black, 4), g); else if (way == 1) { d.DrawGeometry(null, Ui.Line2(Ui.CInk, 11), g); d.DrawGeometry(null, new System.Windows.Media.Pen(Ui.Paper, 1.5) { DashStyle = new System.Windows.Media.DashStyle(new[] { 6.0, 5 }, 0) }, g); } else if (way == 2) { d.DrawGeometry(null, Ui.Line2(System.Windows.Media.Colors.White, 9), g); d.DrawGeometry(null, Ui.Line2(Ui.CRed, 5), g); d.DrawText(Ui.Write("Turn 1", 30, Ui.White, true), new System.Windows.Point(14, 10)); } else { d.DrawGeometry(null, Ui.Line2(System.Windows.Media.Colors.Black, 13), g); d.DrawGeometry(null, Ui.Line2(System.Windows.Media.Colors.White, 9), g); } }
                    var b = new System.Windows.Media.Imaging.RenderTargetBitmap(W, H, 96, 96, System.Windows.Media.PixelFormats.Pbgra32); b.Render(v); var px = new byte[W * H * 4]; b.CopyPixels(px, W * 4, 0); for (int i = 0; i < px.Length; i++) if (i % 4 != 3) px[i] = (byte)Math.Max(0, Math.Min(255, px[i] + (r.Next() - 0.5) * 12));
                    var f = Tracer.Trace(px, W, H, -1, -1); if (f == null) continue; double e = Beside(p, f.Line); if (e > 5) continue; found++; worst = Math.Max(worst, e); if (Stroke.Road(PictureBox2.InMetres(f.Line, f.Closed, 4500), true, 13.5, 0.5) != null) roads++;
                }
            Line(string.Format("pictures: {0} of {1} maps traced, at most {2:0.0} dots beside the road, {3} became roads", found, all, worst, roads), found >= all - 2 && roads == found);
        }
        static double Beside(List<double[]> a, List<double[]> b) { double s = 0; int n = 0; for (int i = 0; i < a.Count; i += 4) { double m = 1e18; foreach (var q in b) m = Math.Min(m, (a[i][0] - q[0]) * (a[i][0] - q[0]) + (a[i][1] - q[1]) * (a[i][1] - q[1])); s += Math.Sqrt(m); n++; } return s / n; }
        static void Made(IFormatProvider inv)
        {
            foreach (var c in RealCircuits.All()) { try { double off; var s = RealCircuits.ToShape(c, out off); var d = new Doc(); d.Use(s, Theme.Find("toscana"), c.Title, 1); Line(string.Format(inv, "real circuit {0}: {1:0} m, at most {2:0.0} m beside the real road", c.Id, d.R.Length, off), RoadEdit.Check(d.R).Count == 0 && off < 14); } catch (Exception ex) { Line("real circuit " + c.Id + ": " + ex.Message, false); } }
            Places(inv);
            Lands();
            int bad = 0; for (uint i = 0; i < 60; i++) { double km = 2 + i % 9; var s = Lines.Dice(i * 7919 + 3, km, (i % 5) / 4.0); if (s == null) { bad++; continue; } var d = new Doc(); var at = Theme.All[i % Theme.All.Length]; if (Units.Of(at.Template) == null) at = Theme.All[0]; d.Use(s, at, "", i); if (RoadEdit.Check(d.R).Count > 0) bad++; }
            Line("dice: 60 tracks rolled, " + bad + " failed", bad == 0);
            int done = 0, kept = 0, tried = 0; for (uint i = 0; i < 12; i++) { var d = new Doc(); d.Use(Lines.Dice(i + 50, 4, 0.5), Theme.All[0], "", i); foreach (var piece in Piece.All) for (int k = 0; k < 5; k++) { tried++; var was = d.R; if (Drop(d, piece, d.L.Length * (k + 0.5) / 5, k % 2 == 0)) done++; else if (ReferenceEquals(was, d.R)) kept++; if (RoadEdit.Check(d.R).Count > 0) kept = -9999; d.Undo(); } }
            Line(string.Format("pieces: {0} of {1} fitted, the rest left the road as it was", done, tried), done > tried / 2 && done + kept == tried);
        }
        // A finished road against the scenery's own land: how far it dips under it, how much of it stands how high, how steep it gets, all of it in the area.
        static string OnLand(Land g, Doc d, out double under, out double bank, out double steep)
        {
            under = bank = steep = 0; var r = d.R; var c = r.Cumulative(); double sum = 0;
            for (int i = 0; i < r.N; i++)
            {
                var q = r.Rows[i]; double top = double.MinValue; for (int k = 1; k < 4; k++) { double e = g.At(q[3 * k], q[3 * k + 2]); under = Math.Max(under, e - q[3 * k + 1]); if (k == 2) top = e; } sum += Math.Max(0, q[7] - top);
                if (i > 8) steep = Math.Max(steep, Math.Abs(q[7] - r.Rows[i - 8][7]) / Math.Max(1, c[i] - c[i - 8]));
            }
            bank = sum / r.N; var bad = RoadEdit.Check(r); return bad.Count > 0 ? bad[0] : !g.Holds(d.L) ? "it leaves the area" : under > 0.15 ? "it lies under the ground by " + under.ToString("0.00") + " m" : null;
        }
        static void Lands()
        {
            var inv = System.Globalization.CultureInfo.InvariantCulture; int seen = 0;
            foreach (var t in Theme.All)
            {
                var g = Land.Of(t.Template); if (g == null) continue; seen++; string why = null; double under, bank, steep, worst = 0, high = 0, most = 0, slow = 0; int n = 0, small = 0; var clock = new System.Diagnostics.Stopwatch(); double size = Math.Min(4.6, g.Across / 1000 * 2.6);
                for (uint i = 0; i < 14 && why == null; i++)
                {
                    var s = Lines.Dice(i * 131 + 7, size * (0.6 + 0.4 * (i % 4) / 3.0), (i % 5) / 4.0); if (s == null) continue; double asked = new Lap(s).Length; clock.Restart(); var d = new Doc(); d.Use(s, t, "", i); slow = Math.Max(slow, clock.Elapsed.TotalMilliseconds); n++; if (d.L.Length < asked * 0.9) small++;
                    why = OnLand(g, d, out under, out bank, out steep); if (why != null) { why = "dice " + i + ": " + why; break; } worst = Math.Max(worst, under); high += bank; most = Math.Max(most, steep); if (steep > 0.24) { why = "dice " + i + ": a slope of " + steep; break; }
                    double before = d.Highest(); d.Roll(0); why = OnLand(g, d, out under, out bank, out steep); if (why == null && steep > 0.06) why = "flat: a slope of " + steep.ToString("0.000"); if (why != null) { why = "dice " + i + " made flat: " + why; break; } d.Undo();
                    double at = d.L.Length * 0.6, was = Tall(d, at); d.Raise(at, 12, 260); if (Math.Abs(Tall(d, at) - was - 12) > 3.5) why = "raised by 12 m: " + (Tall(d, at) - was).ToString("0.0"); d.Raise(at, -40, 260); if (why == null && Tall(d, at) < was - 1.5) why = "pressed into the ground"; if (why == null) why = OnLand(g, d, out under, out bank, out steep); if (why != null) { why = "dice " + i + " raised: " + why; break; }
                    int k = 0; foreach (var node in new List<Node>(d.S.Nodes)) { if (++k % 3 != 0) continue; int id = node.Id; double dx = (k * 37 % 140) - 70, dy = (k * 53 % 140) - 70; d.Reshape(delegate(Shape c) { var q = c.Find(id); if (q != null) { q.X += dx; q.Y += dy; } }, id, true, null); }
                    d.Widen(d.L.Length * 0.3, 19, 200); why = OnLand(g, d, out under, out bank, out steep); if (why != null) { why = "dice " + i + " reshaped: " + why; break; }
                    var e = new Doc(); var kept = d.P.Clone(); e.Open(kept, null); if (!e.Kept || e.Laid || !ReferenceEquals(e.R, kept.Road)) { why = "dice " + i + ": opened again, it was laid anew"; break; } int first = e.S.Nodes[2].Id; e.Reshape(delegate(Shape c) { c.Find(first).X += 6; }, first, true, null); double off = 0; int m = Math.Min(e.R.N, d.R.N); for (int j = m / 2; j < m * 3 / 4; j++) off = Math.Max(off, Math.Abs(e.R.Rows[j][7] - Close(d.R, e.R.Rows[j]))); if (off > 1.6) { why = "dice " + i + ": opened and changed, its far side moved by " + off.ToString("0.0") + " m"; break; }
                    // one from before the land was known: laid down, and undo brings it back
                    var old = d.P.Clone(); old.Road = d.R.Copy(); foreach (var q in old.Road.Rows) for (int j = 1; j < 15; j += 3) q[j] -= 30; e = new Doc(); e.Open(old, null); if (!e.Laid || !e.CanUndo) why = "an old road wasn't laid down"; else why = OnLand(g, e, out under, out bank, out steep); if (why == null) { e.Undo(); if (!ReferenceEquals(e.R, old.Road)) why = "undo didn't bring the old road back"; } if (why != null) { why = "dice " + i + ": " + why; break; }
                }
                foreach (var c in RealCircuits.All()) { if (why != null || g.Across < 2500) break; double off; var s = RealCircuits.ToShape(c, out off); var d = new Doc(); d.Use(s, t, c.Title, 1); why = OnLand(g, d, out under, out bank, out steep); if (why != null) why = c.Id + ": " + why; }
                Line(string.Format(inv, "the land of {0}: {1} roads on it, {2} made smaller, at most {3:0.00} m under the ground, {4:0.0} m over it on average, slopes up to {5:0} %, slowest {6:0} ms{7}", t.Code, n, small, worst, high / Math.Max(1, n), most * 100, slow, why == null ? "" : " (" + why + ")"), why == null && n > 5);
            }
            Info(seen + " of 7 lands known here"); if (seen == 7) OnTheLand(inv);
        }
        static double Built(Doc d) { double m = 0; foreach (double h in d.S.H) m = Math.Max(m, h); return m; }
        static void Middle(Doc d, out double x, out double y) { x = y = 0; foreach (var n in d.S.Nodes) { x += n.X / d.S.Nodes.Count; y += n.Y / d.S.Nodes.Count; } }
        static Doc Made(Theme t, uint i) { var d = new Doc(); d.Use(Lines.Dice(i * 131 + 7, Math.Min(4.6, Land.Of(t.Template).Across / 1000 * 2.6), (i % 5) / 4.0), t, "", i); return d; }
        static void Show(System.Windows.FrameworkElement e, double w, double h) { e.InvalidateVisual(); e.Measure(new System.Windows.Size(w, h)); e.Arrange(new System.Windows.Rect(0, 0, w, h)); e.UpdateLayout(); }
        // What the player does with a road on the land: what was drawn, built or brought along is still there afterwards.
        static void OnTheLand(IFormatProvider inv)
        {
            int n = 0; string why = null; double most = 0;
            foreach (var t in Theme.Ready)
            {
                var g = Land.Of(t.Template); if (g == null || t.Code == "tokyo_kart") continue; double r = Math.Max(290, Math.Min(480, g.Across * 0.2)), cx = g.MidX, cy = -g.MidZ; var ring = new List<double[]>(); for (int i = 0; i < 90; i++) { double a = i * Math.PI / 45, q = r * (1 + 0.2 * Math.Cos(2 * a)); ring.Add(new[] { cx + q * Math.Cos(a), cy + q * Math.Sin(a) }); }
                var d = new Doc(); d.Blank(t); var m = new MapView(d); Show(m, 1000, 700); double x, y, x0 = 0, y0 = 0; var s = Stroke.Road(ring, true, 13.5, 1.7); if (!g.Holds(new Lap(s))) continue; foreach (var q in s.Nodes) { x0 += q.X / s.Nodes.Count; y0 += q.Y / s.Nodes.Count; }
                if (!m.Line(ring, true)) { why = t.Code + ": no road"; break; } Middle(d, out x, out y); double off = Math.Sqrt((x - x0) * (x - x0) + (y - y0) * (y - y0)); most = Math.Max(most, off); n++; if (off > 5) { why = t.Code; break; }
            }
            Line(string.Format(inv, "drawn by hand on the land: {0} sceneries, the road stays where it was drawn, {1:0} m off at most{2}", n, most, why == null ? "" : " (" + why + ")"), why == null && n >= 5);
            why = null; n = 0; foreach (var t in Theme.Ready) for (uint i = 0; i < 4 && why == null; i++)
                {
                    var a = Made(t, i); foreach (var q in new List<Node>(a.S.Nodes)) { int id = q.Id; if (id % 2 == 0) a.Reshape(delegate(Shape c) { var w = c.Find(id); if (w != null) { w.X += 23; w.Y -= 17; } }, id, true, null); }
                    var d = new Doc(); var strip = new Strip(d); d.Open(PwyFormat.FromPayload(PwyFormat.Payload(a.P)), null); Show(strip, 1300, 112); strip.Hold(0.45, 60); for (int k = 1; k < 5; k++) { strip.Move(new System.Windows.Point(600, 60 - 8 * k)); try { Show(strip, 1300, 112); } catch (Exception e) { why = t.Code + " " + i + ": " + e.Message; } } strip.Let(); n++;
                }
            Line("the hills pulled up on " + n + " opened tracks" + (why == null ? "" : " (" + why + ")"), why == null);
            why = null; n = 0; foreach (var t in Theme.Ready)
            {
                var d = Made(t, 3); double at = d.L.Length * 0.6; d.Raise(at, 15, 260); double was = Built(d); d.Resize(d.L.Length * (t.Code == "tokyo_kart" ? 0.97 : 1.02)); if (Built(d) < was - 2) why = t.Code + ": the length took what was built up"; d.Undo(); string to = t.Code == "eifel" ? "toscana" : "eifel"; double len = d.L.Length; d.Set(delegate(TrackProject p) { p.Theme = to; }, null); if (Built(d) < was - 2) why = t.Code + ": another place took what was built up"; if (t.Code != "tokyo_kart") { d.Set(delegate(TrackProject p) { p.Theme = "tokyo_kart"; }, null); double small = d.L.Length; d.Set(delegate(TrackProject p) { p.Theme = to; }, null); if (d.L.Length < len * 0.9 || small > len) why = t.Code + ": it stayed small, " + d.L.Length.ToString("0") + " of " + len.ToString("0") + " m"; }
                d = Made(t, 2); at = d.L.Length * 0.5; for (int k = 0; k < 3; k++) d.Raise(at, 30, 260); was = Built(d); var e = new Doc(); e.Open(PwyFormat.FromPayload(PwyFormat.Payload(d.P)), null); if (e.Laid) why = t.Code + ": a road built up by " + was.ToString("0") + " m was laid down when it was opened again"; n++; if (why != null) break;
            }
            foreach (var c in RealCircuits.All()) { if (why != null) break; double off; var d = new Doc(); d.Use(RealCircuits.ToShape(c, out off), Theme.Find("eifel"), c.Title, 1); double was = Built(d); d.Resize(d.L.Length * 1.01); if (Built(d) < was - 1) why = c.Id + ": the length took its hills"; }
            Line("built up in " + n + " places, and still there after another length, another place and opening it again" + (why == null ? "" : " (" + why + ")"), why == null);
            // the land comes while a track is open: not in the middle of a pull, and nothing jumps
            string with = GameStore.Gt5Dir, none = Path.Combine(Path.GetTempPath(), "gt5cm_" + Guid.NewGuid().ToString("N")); why = null;
            try
            {
                Directory.CreateDirectory(none); GameStore.Gt5Dir = none; Land.Forget(); var d = Made2(4); int id = d.S.Nodes[3].Id; d.Reshape(delegate(Shape c) { c.Find(id).X += 10; }, id, true, null); d.Begin(); GameStore.Gt5Dir = with; Land.Forget(); var held = d.R; d.Landed(); if (!ReferenceEquals(held, d.R)) why = "it was laid down in the middle of a pull"; d.End(); d.Landed(); if (why == null && (!d.Laid || !d.S.Lies)) why = "it wasn't laid down"; d.Undo(); d.Undo(); double x0, y0, x1, y1; Middle(d, out x0, out y0); d.Reshape(delegate(Shape c) { c.Find(id).X += 10; }, id, true, null); Middle(d, out x1, out y1); if (why == null && Math.Abs(x1 - x0) + Math.Abs(y1 - y0) > 60) why = "after undo it jumped by " + Math.Abs(x1 - x0).ToString("0") + " m";
                // only looked at: nothing to keep
                d = Made(Theme.Find("eifel"), 4); var old = d.P.Clone(); old.Road = d.R.Copy(); foreach (var q in old.Road.Rows) for (int j = 1; j < 15; j += 3) q[j] -= 30; d = new Doc(); d.Open(old, null); if (why == null && !d.OnlyLaid) why = "an opened track counts as changed"; d.WidthAll(12); if (why == null && d.OnlyLaid) why = "a changed track counts as only looked at";
                // a damaged file is thrown away, so that the land is read again
                string to = Path.Combine(none, "coursemaker", "land"); Directory.CreateDirectory(to); foreach (string f in Directory.GetFiles(Path.Combine(with, "coursemaker", "land"), "*.land")) File.Copy(f, Path.Combine(to, Path.GetFileName(f))); GameStore.Gt5Dir = none; Land.Forget(); bool all = Land.All; string bad = Path.Combine(to, "100.land"); var bytes = File.ReadAllBytes(bad); Array.Resize(ref bytes, bytes.Length / 2); File.WriteAllBytes(bad, bytes); Land.Forget(); if (why == null && (!all || Land.All || File.Exists(bad))) why = "a damaged land file is still there";
            }
            finally { GameStore.Gt5Dir = with; Land.Forget(); try { Directory.Delete(none, true); } catch { } }
            Line("the land comes while a track is open; one only looked at; a damaged file" + (why == null ? "" : " (" + why + ")"), why == null);
        }
        static Doc Made2(uint i) { var d = new Doc(); d.Use(Lines.Dice(i * 131 + 7, 4.2, (i % 5) / 4.0), Theme.Find("eifel"), "", i); return d; }
        static double Tall(Doc d, double at) { var c = d.R.Cumulative(); double f = at / d.L.Length * d.R.Length; int i = Array.BinarySearch(c, f); if (i < 0) i = ~i; return d.R.Rows[Math.Max(0, Math.Min(d.R.N - 1, i))][7]; }
        static double Close(StoredRoad r, float[] q) { double best = 1e18, y = 0; foreach (var p in r.Rows) { double a = p[6] - q[6], b = p[8] - q[8], e = a * a + b * b; if (e < best) { best = e; y = p[7]; } } return y; }
        // Each scenery builds with units of its own: loops and one-way roads made there, changed there, and brought there from every other one.
        static void Places(IFormatProvider inv)
        {
            var all = Array.FindAll(Theme.All, delegate(Theme t) { return Units.Can(t.Template, true) && Units.Can(t.Template, false); });
            foreach (var t in Theme.All)
            {
                if (Array.IndexOf(all, t) >= 0) continue;
                // Not offered; a track that is there already opens as it is, and leaves with a word when it is changed.
                var d = new Doc(); d.Use(Lines.Dice(77, 4, 0.5), all[0], "", 5); var p = d.P.Clone(); p.Road = d.R.Copy(); p.Road.TemplateCode = t.Template; p.Road.Edited = false; var own = p.Road;
                var e = new Doc(); e.Open(p, null); bool stays = ReferenceEquals(e.R, own) && e.T == t && e.Left == null; int id = e.S.Nodes[3].Id;
                bool moves = e.Reshape(delegate(Shape c) { c.Find(id).X += 20; }, id, true, null) && e.Left == t && e.T == all[0] && RoadEdit.Check(e.R).Count == 0; e.Undo(); stays &= e.T == t;
                p = p.Clone(); p.Road = own.Copy(); p.Road.Edited = true; e = new Doc(); e.Open(p, null); moves &= e.Left == t && e.T == all[0] && RoadEdit.Check(e.R).Count == 0;
                Line("scenery " + t.Code + ": NOT OFFERED, its units aren't known; tracks there " + (stays ? "open as they are" : "don't stay") + (moves ? ", a change moves them" : ", a change goes wrong"), stays && moves && Array.IndexOf(Theme.Ready, t) < 0);
            }
            foreach (var t in all)
            {
                int roads = 0; string wrong = null; double least = 9, most = 0; Action<StoredRoad> look = delegate(StoredRoad r) { roads++; if (wrong == null) wrong = r.TemplateCode != t.Template ? "not there" : Misplaced(r, ref least, ref most); };
                for (uint i = 0; i < 16 && wrong == null; i++)
                {
                    var s = Lines.Dice(i * 31 + 7, 2 + i % 6, 0.3 + (i % 3) * 0.3); if (i % 2 == 1) s = OneWay(s); if (s == null) { wrong = "no shape"; break; }
                    var d = new Doc(); d.Use(s, all[i % all.Length], "", i); d.Set(delegate(TrackProject p) { p.Theme = t.Code; }, null); look(d.R);
                    var kept = new Doc(); var q = d.P.Clone(); kept.Open(q, null); look(kept.R); kept.Set(delegate(TrackProject p) { p.Theme = all[(i + 1) % all.Length].Code; }, null); kept.Set(delegate(TrackProject p) { p.Theme = t.Code; }, null); look(kept.R);
                    foreach (var e in new[] { d, kept }) for (int k = 0; k < 4; k++) { int id = e.S.Nodes[1 + k % (e.S.Nodes.Count - 2)].Id; if (e.Reshape(delegate(Shape c) { var n = c.Find(id); n.X += 60 - 35 * k; n.Y += 45 * k - 50; }, id, true, null)) look(e.R); }
                    q = d.P.Clone(); q.Road = d.R.Copy(); foreach (var z in q.Road.Zones) z.Kind = z.Start == 0 ? 9u : 2 + z.Kind % 15; q.Road.TemplateCode = t.Template; kept = new Doc(); kept.Open(q, null); if (t.Code != "toscana" || !q.Circuit) look(kept.R);      // as older versions wrote them
                }
                Line(string.Format(inv, "scenery {0}: {1} roads, units {2:0.00} to {3:0.00} of their length{4}", t.Code, roads, least, most, wrong == null ? "" : ": " + wrong), wrong == null);
            }
        }
        static Shape OneWay(Shape s) { if (s == null) return null; var l = new Lap(s); var line = new List<double[]>(); double x, y, tx, ty, k; for (double a = 0; a < l.Length * 0.8; a += 10) { l.At(a, out x, out y, out tx, out ty, out k); line.Add(new[] { x, y }); } return Stroke.Road(line, false, 13, 0.5); }
        static string Misplaced(StoredRoad r, ref double least, ref double most)
        {
            var bad = RoadEdit.Check(r); if (bad.Count > 0) return bad[0]; var u = Units.Of(r.TemplateCode); if (u == null) return "its units aren't known"; int joins = 0; double at = 0;
            foreach (var z in Units.Run(r))
            {
                if (z.Kind >= u.Length) return "a unit it doesn't have"; var k = u[z.Kind]; double len = z.End - z.Start, f = len / k.Length, line = z.Start + len * k.Ratio; if (Math.Abs(z.Start - at) > 0.01) return "a gap"; at = z.End;
                if (k.Role == Unit.Plain) { least = Math.Min(least, f); most = Math.Max(most, f); if (f < 0.5 || f > 1.6) return "a unit of " + len.ToString("0") + " m"; }
                if (k.Role == Unit.Join) joins++;
                if (k.Role == Unit.Loop || k.Role == Unit.First) { if (r.Closed != (k.Role == Unit.Loop) || z.Start != 0 || Math.Abs(line - r.StartDistance) > 1) return "the start isn't on its line"; }
                if (k.Role == Unit.Last && (r.Closed || Math.Abs(z.End - r.Length) > 0.1 || Math.Abs(line - r.GoalDistance) > 1)) return "the finish isn't on its line";
            }
            return joins == r.SectionBounds.Count || Units.With(r.TemplateCode, Unit.Join) == null ? null : "a section without its join";
        }
        static bool Drop(Doc d, Piece p, double s, bool left) { int held = -1; if (p.Tunes) return d.Tune(delegate(Shape c, Lap l) { int h; p.Put(c, l, s, left, out h); }, null); return d.Reshape(delegate(Shape c) { p.Put(c, d.L, s, left, out held); }, held, true, null); }

        // A stand-in for the running game: does what the live folder asks of it, with a car that goes round.
        class FakeGame
        {
            readonly string gt5, dir; Thread t; public volatile bool Stop, Fail; public volatile int Done, Bad; public volatile string At = "", View = ""; public volatile StoredRoad Road; public volatile byte[] Raw;
            public FakeGame(string g) { gt5 = g; dir = Path.Combine(g, "coursemaker", "live"); }
            public bool Start() { t = new Thread(Go) { IsBackground = true }; t.Start(); return true; }
            public void End() { Stop = true; if (t != null) t.Join(2000); }
            void Go()
            {
                var f = new LiveFolder(gt5); var c = System.Globalization.CultureInfo.InvariantCulture; double along = 0; string state = "menu", why = "";
                while (!Stop)
                {
                    Thread.Sleep(60); var ed = f.Read("editor.txt"); if (ed == null || LiveFolder.Unix() - LiveFolder.Num(ed, "alive", 0) > 5) continue; var w = f.Read("want.txt"); int seq = (int)LiveFolder.Num(w, "seq", 0);
                    if (seq > Done)
                    {
                        Say("alive=" + LiveFolder.Unix() + "\nseq=" + Done + "\nstate=busy\n"); Thread.Sleep(150);
                        try { Raw = File.ReadAllBytes(Path.Combine(dir, "track.pwy")); var p = PwyFormat.FromPayload(Raw); if (RoadEdit.Check(p.Road).Count > 0) Bad++; Road = p.Road; At = LiveFolder.Str(w, "at"); View = LiveFolder.Str(w, "view"); double at = LiveFolder.Num(w, "at", -1); if (at >= 0) along = at; } catch { Bad++; }
                        state = Fail ? "failed" : "track"; why = Fail ? "scenery" : ""; Done = seq;
                    }
                    string s = "alive=" + LiveFolder.Unix() + "\nseq=" + Done + "\nstate=" + state + "\n" + (why != "" ? "why=" + why + "\n" : ""); var r = Road;
                    if (r != null && !Fail) { along = (along + 40 * 0.06) % r.Length; var m = r.Rows[Math.Min(r.N - 1, (int)(along / r.Length * r.N))]; s += string.Format(c, "mine=1\nshown=1\nx={0:0.00} y={1:0.00} z={2:0.00}\nspeed=144\nalong={3:0.0}\n", m[6], m[7], m[8], along); }
                    Say(s);
                }
            }
            void Say(string s) { try { LiveFolder.Text(Path.Combine(dir, "game.txt"), s); } catch { } }
        }
        static bool Until(System.Windows.Threading.Dispatcher d, double seconds, Func<bool> done)
        {
            var end = DateTime.Now.AddSeconds(seconds); while (DateTime.Now < end) { d.Invoke(System.Windows.Threading.DispatcherPriority.Background, new Action(delegate { })); if (done()) return true; Thread.Sleep(10); } return done();
        }
        static double Metres(string s) { double v; return double.TryParse(s, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out v) ? v : double.NaN; }
        // The editor itself, without a window: a line drawn, kept, shown in the stand-in game, changed there.
        // The window without a mouse: every control of every page is reached in a direction, and a made-up controller changes the road.
        static void Controls(Shell sh)
        {
            string lost = ""; var ed = sh.Ed; ed.Show(1); Action<string, System.Windows.FrameworkElement> all = delegate(string what, System.Windows.FrameworkElement page)
            {
                sh.UpdateLayout(); var stops = Stops.Of(page); var seen = new HashSet<System.Windows.FrameworkElement>(); var go = new Queue<System.Windows.FrameworkElement>(); var first = Stops.First(page); if (first == null) { lost += " " + what + ": nothing"; return; } seen.Add(first); go.Enqueue(first);
                while (go.Count > 0) { var a = go.Dequeue(); for (int k = 0; k < 4; k++) { var b = Stops.Next(page, a, k == 0 ? 1 : k == 1 ? -1 : 0, k == 2 ? 1 : k == 3 ? -1 : 0); if (b != null && seen.Add(b)) go.Enqueue(b); } }
                foreach (var f in stops) if (!seen.Contains(f)) lost += " " + what + ": " + System.Windows.Automation.AutomationProperties.GetName(f);
            };
            foreach (Tool t in Enum.GetValues(typeof(Tool))) { ed.Use(t); all("editor " + t, ed); } ed.Use(Tool.Shape); ed.Show(2); all("editor in 3D", ed); ed.Show(1); new RealBox(sh).Show(); all("circuits", sh.Page2); sh.Close(); new DiceBox(sh).Show(); all("dice", sh.Page2); sh.Close(); sh.Home(); all("start", sh.First); sh.Edit();
            Line("without a mouse: every control is reached" + lost, lost == "");

            var p = new PadState { On = true }; Action<int, double, double> press = delegate(int keys, double x, double y) { p.Keys = keys; p.LX = x; p.LY = y; sh.Pilot.Step(p, 0.016); Until(sh.Dispatcher, 0.02, delegate { return false; }); p.Keys = 0; p.LX = p.LY = 0; sh.Pilot.Step(p, 0.016); };
            ed.Use(Tool.Shape); ed.Map.Choose(-1); sh.Pilot.Step(p, 0.016); var r0 = sh.D.R; press(PadState.R, 0, 0); int id = ed.Map.Selected; var n0 = id < 0 ? null : sh.D.S.Find(id); double wasX = n0 == null ? 0 : n0.X; press(PadState.Right, 0, 0); bool moved = id >= 0 && sh.D.S.Find(id).X > wasX && RoadEdit.Check(sh.D.R).Count == 0; press(PadState.B, 0, 0); Line("controller: a corner is picked, pulled and let go", moved && ed.Map.Selected < 0);
            ed.Use(Tool.Hills); press(PadState.R, 0, 0); press(PadState.R, 0, 0); var r1 = sh.D.R; for (int i = 0; i < 12; i++) press(PadState.Up, 0, 0); double up = 0; for (int i = 0; i < r1.N && i < sh.D.R.N; i++) up = Math.Max(up, sh.D.R.Rows[i][7] - r1.Rows[i][7]); bool rose = up > 1.5 && up < 12; ed.Use(Tool.Width); press(PadState.L, 0, 0); r1 = sh.D.R; press(PadState.Right, 0, 0); bool wider = !ReferenceEquals(r1, sh.D.R); ed.Use(Tool.Piece); ed.Carry(Piece.All[5]); press(PadState.R, 0, 0); r1 = sh.D.R; press(PadState.A, 0, 0); bool put = !ReferenceEquals(r1, sh.D.R); Line("controller: hills, width and a piece" + (rose ? "" : " no hill: " + up.ToString("0.0")) + (wider ? "" : " no width") + (put ? "" : " no piece"), rose && wider && put && RoadEdit.Check(sh.D.R).Count == 0);
            press(PadState.B, 0, 0); ed.Use(Tool.Shape); double mx = ed.Map.X; ed.Show(0); press(0, 1, 0); bool slid = ed.Map.X > mx; ed.Show(1); new DiceBox(sh).Show(); sh.UpdateLayout(); press(PadState.B, 0, 0); bool shut = !sh.Asking; for (int i = 0; i < 60 && !ReferenceEquals(sh.D.R, r0) && sh.D.CanUndo; i++) press(PadState.X, 0, 0); Line("controller: the map moves, back closes, undo goes back", slid && shut && ReferenceEquals(sh.D.R, r0));
        }

        static void Window()
        {
            string root = Path.Combine(Path.GetTempPath(), "gt5coursemaker-window-" + Guid.NewGuid().ToString("N")), was = GameStore.Gt5Dir, dir = Prefs.Dir, lib = Library.Dir; FakeGame game = null; Shell sh = null;
            try
            {
                string gt5 = Path.Combine(root, "GT5"); Directory.CreateDirectory(gt5); GameStore.Gt5Dir = gt5; Prefs.Dir = Path.Combine(root, "own"); Library.Dir = Path.Combine(root, "own", "tracks"); Ui.Still = true;
                sh = new Shell(new Prefs(null)); var d = sh.Dispatcher; sh.Measure(new System.Windows.Size(1200, 800)); sh.Arrange(new System.Windows.Rect(0, 0, 1200, 800)); sh.New();
                var line = new List<double[]>(); for (int i = 0; i < 90; i++) { double a = i * 6.2832 / 90; line.Add(new[] { Math.Cos(a) * (700 + 160 * Math.Sin(3 * a)), Math.Sin(a) * 480 }); }
                sh.Ed.Map.Line(line, true); Line("window: a line drawn is a road", sh.D.Has && RoadEdit.Check(sh.D.R).Count == 0); int node = sh.D.S.Nodes[1].Id;
                Func<double, bool> pull = delegate(double m) { return sh.D.Reshape(delegate(Shape c) { var n = c.Find(node); if (n != null) n.X += m; }, node, true, null); };
                Controls(sh);
                game = new FakeGame(gt5); bool up = false; var g = game; sh.Live.Running = delegate { return up; }; sh.Live.Launch = delegate { up = true; return g.Start(); }; sh.Live.Press();
                Line("show in game: started, the road is there", Until(d, 12, delegate { return g.Done > 0 && sh.Live.There; })); Line("show in game: the car waits before the line (" + g.At + ")", g.View == "car" && Math.Abs(Metres(g.At) - (sh.D.R.StartDistance - 25)) < 1);
                int n0 = g.Done; bool ok = pull(30); Line("show in game: a change arrives, the car stays", ok && Until(d, 6, delegate { return g.Done > n0; }) && g.At == "-1.0" && g.View == "keep" && Same(g.Raw, PwyFormat.Payload(Saved(sh.D.P))));
                n0 = g.Done; for (int i = 0; i < 12; i++) { pull(i % 2 == 0 ? 8 : -8); Until(d, 0.08, delegate { return false; }); } Until(d, 1.5, delegate { return false; }); Line("show in game: twelve quick changes are sent as " + (g.Done - n0), g.Done > n0 && g.Done - n0 <= 3 && Same(g.Raw, PwyFormat.Payload(Saved(sh.D.P))));
                n0 = g.Done; sh.Live.DriveFrom(900); Line("show in game: drive here", Until(d, 5, delegate { return g.Done > n0; }) && Math.Abs(Metres(g.At) - 900) < 20 && g.View == "car");
                g.Fail = true; n0 = g.Done; pull(20); Line("show in game: the game's no is said", Until(d, 6, delegate { return g.Done > n0; }) && Until(d, 2, delegate { return sh.Ed.GameSays == sh.Live.Go(); }) && g.Bad == 0); g.Fail = false;
                n0 = g.Done; using (new FileStream(Path.Combine(gt5, "coursemaker", "live", "track.pwy"), FileMode.Open, FileAccess.Read, FileShare.None)) { pull(14); Until(d, 1.6, delegate { return false; }); } Line("show in game: a file held by another program goes out later", Until(d, 6, delegate { return g.Done > n0; }) && Same(g.Raw, PwyFormat.Payload(Saved(sh.D.P))));
                n0 = g.Done; sh.New(); Until(d, 1, delegate { return false; }); bool alive = sh.Live.On && g.Done == n0; sh.Ed.Map.Line(line, true); node = sh.D.S.Nodes[1].Id; for (int i = 0; i < 4; i++) pull(6); Line("show in game: an empty page sends nothing, the next road does", alive && Until(d, 6, delegate { return g.Done > n0; }));
                up = false; g.End(); Line("show in game: the game closed is noticed", Until(d, 12, delegate { return !sh.Live.On; }) && !File.Exists(Path.Combine(gt5, "coursemaker", "live", "editor.txt")));
                pull(12); Line("window: the track is kept by itself", Until(d, 6, delegate { var all = Library.All(); if (all.Count != 2) return false; foreach (var k in all) if (k.P.Road != null && Same(PwyFormat.BuildPlain(k.P), PwyFormat.BuildPlain(sh.D.P))) return true; return false; }));
                int back = 0; while (sh.D.CanUndo) { sh.D.Undo(); back++; } Line("window: " + back + " steps undone, the paper is empty again", back > 3 && !sh.D.Has); while (sh.D.CanRedo) sh.D.Redo(); Line("window: and done again", sh.D.Has && RoadEdit.Check(sh.D.R).Count == 0);
            }
            catch (Exception ex) { Line("window: " + ex, false); }
            finally { if (game != null) game.End(); if (sh != null) { try { sh.Live.Close(); } catch { } } View3D.Close(); GameStore.Gt5Dir = was; Prefs.Dir = dir; Library.Dir = lib; try { Directory.Delete(root, true); } catch { } }
        }
        static TrackProject Saved(TrackProject p) { p = p.Clone(); p.Road = RoadEdit.ForSave(p.Road, p); return p; }

        static void SaveChecks()
        {
            try
            {
                var made = new Doc(); made.Use(Lines.Dice(5, 4, 0.5), Theme.Find("toscana"), "", 5); var t = made.P; t.Title = ""; t.Author = "";
                // a damaged count in a track file is refused as "not a track", not a crash or a huge allocation
                var plain = PwyFormat.BuildPlain(GameSave.ForGame(t, null));
                int bad = 0;
                foreach (int at in new[] { 7, 59 })   // the frame's payload length; the number of rows (empty title and author)
                {
                    var b = (byte[])plain.Clone();
                    b[at] = 0x7F; b[at + 1] = 0xFF; b[at + 2] = 0xFF; b[at + 3] = 0xF0;
                    try { PwyFormat.Parse(b); }
                    catch (InvalidDataException) { bad++; }
                    catch (Exception) { }
                }
                Line("read: a track file with a damaged count is refused plainly", bad == 2);

                // the save lock: held, shared by the helpers this program runs, and really locked against others
                string dir = Path.Combine(Path.GetTempPath(), "gt5coursemaker-lock-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(dir);
                try
                {
                    bool held, others = false, again;
                    using (SaveLock.Take(dir))
                    {
                        using (SaveLock.Take(dir)) { }
                        held = SaveLock.HeldPath(dir) != null;
                        using (var fs = new FileStream(Path.Combine(dir, SaveLock.FileName), FileMode.Open, FileAccess.ReadWrite, FileShare.ReadWrite))
                            try { fs.Lock(0, 1); fs.Unlock(0, 1); } catch (IOException) { others = true; }
                    }
                    using (var fs = new FileStream(Path.Combine(dir, SaveLock.FileName), FileMode.Open, FileAccess.ReadWrite, FileShare.ReadWrite))
                        try { fs.Lock(0, 1); fs.Unlock(0, 1); again = true; } catch (IOException) { again = false; }
                    Line("save lock: taken, kept while in use, closed to other programs, and free again after", held && others && again && SaveLock.HeldPath(dir) == null);
                }
                finally { try { Directory.Delete(dir, true); } catch { } }
            }
            catch (Exception ex) { Line("save checks: " + ex.GetType().Name + " " + ex.Message, false); }
        }

        // --write-test changes a copy: each game folder's course and db folders (and the install's EBOOT.elf, for a
        // region's key) in a temporary folder that GameStore then uses. Returns that folder, deleted after the test.
        public static string UseCopy()
        {
            GC.KeepAlive(CourseHelper.Available);   // the helper is looked up from the install before the switch
            string root = Path.Combine(Path.GetTempPath(), "gt5coursemaker-writetest-" + Guid.NewGuid().ToString("N"));
            string gt5 = Path.Combine(root, "GT5");
            foreach (var f in GameStore.Folders())
            {
                string game = Path.GetDirectoryName(f.UsrDir);
                string to = Path.Combine(Path.Combine(Path.Combine(Path.Combine(gt5, "hdd0"), "game"), Path.GetFileName(game)), "USRDIR");
                Directory.CreateDirectory(to);
                foreach (var sub in new[] { "course", "db" }) CopyTree(Path.Combine(f.UsrDir, sub), Path.Combine(to, sub));
                string sfo = Path.Combine(game, "PARAM.SFO");
                if (File.Exists(sfo)) File.Copy(sfo, Path.Combine(Path.GetDirectoryName(to), "PARAM.SFO"));
            }
            string eboot = GameStore.Eboot();
            if (eboot != null)
            {
                Directory.CreateDirectory(Path.Combine(gt5, "input"));
                File.Copy(eboot, Path.Combine(Path.Combine(gt5, "input"), "EBOOT.elf"));
            }
            GameStore.Gt5Dir = gt5;
            return root;
        }

        static void CopyTree(string from, string to)
        {
            if (!Directory.Exists(from)) return;
            Directory.CreateDirectory(to);
            foreach (var file in Directory.GetFiles(from))
                if (Path.GetFileName(file).IndexOf(".backup-", StringComparison.OrdinalIgnoreCase) < 0)   // the helper's old copies stay out
                    File.Copy(file, Path.Combine(to, Path.GetFileName(file)));
            foreach (var d in Directory.GetDirectories(from)) CopyTree(d, Path.Combine(to, Path.GetFileName(d)));
        }

        // Saving into the game: over a track, and into a new place (with the install's helper). On a copy (UseCopy).
        // The helper joins a loop's pieces up to the start line when the game needs it (course_tracks.py start_in_first_piece).
        static TrackProject AsSaved(TrackProject p, TrackProject back)
        {
            int less = p.Road.Segments.Count - back.Road.Segments.Count;
            if (less <= 0) return p;
            var q = p.Clone();
            q.Road = p.Road.Copy();
            var last = q.Road.Segments[less];
            q.Road.Segments.RemoveRange(0, less + 1);
            q.Road.Segments.Insert(0, new RoadSegment { Start = 0, Points = last.Start + last.Points, Radius = 0 });
            return q;
        }

        static void WriteTests()
        {
            var folders = GameStore.Folders();
            if (folders.Count == 0) { Info("write: no game folder"); return; }
            var f = folders[0];
            var tracks = GameStore.Tracks(f);
            Info("write: track helper " + (CourseHelper.Available ? "found" : "not found"));
            string said;
            foreach (var t in tracks)
            {
                try
                {
                    var p = PwyFormat.Read(t.Pwy);
                    p.Title = p.Title + " (edited)";
                    var d = new Doc(); d.Open(p, null); int id = d.S.Nodes[d.S.Nodes.Count / 2].Id;
                    Line("write: " + t.Name + " reshaped", d.Reshape(delegate(Shape c) { var n = c.Find(id); n.X += 40; n.Y -= 30; }, id, true, null)); p = d.P;
                    var outP = GameSave.ForGame(p, f);
                    int listed; string backups;
                    GameSave.Replace(outP, f, t.Slot, out listed, out backups);
                    var back = PwyFormat.Read(t.Pwy);
                    Line("write: " + t.Name + " replaced and read back the same", Same(PwyFormat.BuildPlain(back), PwyFormat.BuildPlain(AsSaved(outP, back))));
                    Line("write: a copy of the old " + t.Name + " kept", backups != null && Directory.GetFiles(backups, t.Name + "-*.pwy").Length > 0);
                    Line("write: both pictures written", File.Exists(GameStore.ThumbPath(f, t.Slot, "L")) && File.Exists(GameStore.ThumbPath(f, t.Slot, "M")));
                    if (listed == 0) Info("write: " + t.Name + " has no entry in this save's track list");
                    else if (CourseHelper.Available) Line("write: its entry in the game's track list brought up to date", listed == 1);
                    Line("write: no stray copies left in the course folder", Directory.GetFiles(f.CourseDir, "*.backup-*").Length == 0);
                }
                catch (Exception ex) { Line("write: replacing " + t.Name + ": " + ex.GetType().Name + " " + ex.Message, false); }
            }
            if (CourseHelper.Available)
            {
                try
                {
                    var d = new Doc(); d.Use(Lines.Dice(777, 4, 0.5), Theme.Find("toscana"), "Course Maker test", 777); var q = d.P; q.Author = "selftest";
                    var outQ = GameSave.ForGame(q, f);
                    int slot = GameSave.AddNew(outQ, f, out said);
                    Info("write: helper said: " + said.Replace("\r", "").Replace("\n", " / "));
                    Line("write: a new track added as course" + slot.ToString("0000"), slot > 0 && File.Exists(GameStore.PwyPath(f, slot)));
                    if (slot > 0)
                    {
                        var nb = PwyFormat.Read(GameStore.PwyPath(f, slot));
                        Line("write: the new track reads back the same", Same(PwyFormat.BuildPlain(nb), PwyFormat.BuildPlain(AsSaved(outQ, nb))));
                    }
                }
                catch (Exception ex) { Line("write: adding a track: " + ex.GetType().Name + " " + ex.Message, false); }
                CourseHelper.Run(f, out said, "list");
                Info("write: the game's track list now: " + said.Replace("\r", "").Replace("\n", " / "));
            }
        }
    }
}
