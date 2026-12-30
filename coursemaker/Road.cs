// GT5 Course Maker: the road the game races, as its track file stores it, and the changes made to it here.
//
// The file keeps the road as rows across it, a few metres apart, each with five points: the outer edge of the
// left verge, the left road edge, the centre, the right road edge and the outer edge of the right verge (left as
// seen in the direction of travel). x and z are flat on the ground, y is the height. On a loop the last row is
// the first one again. Segments group the rows into straights (radius 0) and corners (radius, negative to the
// right); zones mark stretches along the road in metres; section bounds are where the editor's sections meet.
//
// A StoredRoad is never changed once made: each edit makes a new one, so Undo can keep the old ones cheaply.
using System;
using System.Collections.Generic;

namespace Gt5CourseMaker
{
    class RoadSegment { public int Points, Start; public float Radius; public RoadSegment Copy() { return (RoadSegment)MemberwiseClone(); } }
    class RoadZone { public uint Kind; public float Start, End; public bool Above; public RoadZone Copy() { return (RoadZone)MemberwiseClone(); } }

    class StoredRoad
    {
        public float[][] Rows;
        public List<RoadSegment> Segments = new List<RoadSegment>();
        public List<float[]> Vec94 = new List<float[]>();
        public List<float> SectionBounds = new List<float>();
        public List<RoadZone> Zones = new List<RoadZone>();
        public float Length, StartDistance, GoalDistance;
        public uint Flags = 1, Version = PwyFormat.CurrentVersion, ParamVersion = PwyFormat.CurrentVersion, UnknownDc = 1, DateTime;
        public ulong TemplateCode = 0x0000002900000101UL;
        public bool HasParams = true;
        public byte FrameTag = 0x0A, FrameSub = 0x06;
        public byte[] FrameTail = { 0 };
        public byte[] PayloadTail;
        public bool FromPreview, Edited;   // made here; kept in project files for older versions
        public string Circuit;        // built from a real circuit (Circuits.cs): its id, for the OSM credit

        public bool Closed { get { return (Flags & 1) != 0; } }
        public int N { get { return Rows.Length; } }

        // A copy that shares the rows (they are never changed in place).
        public StoredRoad Copy()
        {
            var r = (StoredRoad)MemberwiseClone();
            r.Rows = (float[][])Rows.Clone();
            r.Segments = new List<RoadSegment>(); foreach (var s in Segments) r.Segments.Add(s.Copy());
            r.Zones = new List<RoadZone>(); foreach (var z in Zones) r.Zones.Add(z.Copy());
            r.SectionBounds = new List<float>(SectionBounds);
            r.Vec94 = new List<float[]>(Vec94);
            return r;
        }

        public double[] Cumulative()
        {
            var c = new double[N];
            for (int i = 1; i < N; i++)
            {
                double dx = Rows[i][6] - Rows[i - 1][6], dy = Rows[i][7] - Rows[i - 1][7], dz = Rows[i][8] - Rows[i - 1][8];
                c[i] = c[i - 1] + Math.Sqrt(dx * dx + dy * dy + dz * dz);
            }
            return c;
        }
    }

    static class RoadGeometry
    {
        public static double Angle(double a) { while (a > Math.PI) a -= 2 * Math.PI; while (a < -Math.PI) a += 2 * Math.PI; return a; }
    }

    // The game's rules for a stored road.
    static class RoadEdit
    {
        // The parts of a track file whose meaning isn't known, from one of the game's own.
        public static StoredRoad Adopt(StoredRoad mine, StoredRoad theirs)
        {
            var r = mine.Copy(); r.UnknownDc = theirs.UnknownDc; r.Version = theirs.Version; r.ParamVersion = theirs.ParamVersion; r.FrameTag = theirs.FrameTag; r.FrameSub = theirs.FrameSub; r.FrameTail = theirs.FrameTail; return r;
        }

        // Just before writing: one section boundary fewer than there are sections (spread evenly along the road if
        // the counts differ). The road's date stays as it is.
        public static StoredRoad ForSave(StoredRoad road, TrackProject p)
        {
            var r = road.Copy();
            int want = Math.Max(0, p.Sections.Count - 1);
            if (r.SectionBounds.Count != want)
            {
                r.SectionBounds = new List<float>();
                for (int k = 1; k <= want; k++) r.SectionBounds.Add((float)(r.Length * k / (want + 1)));
            }
            return r;
        }

        // The game's rules for a stored road (FORMAT.md, "Editing rules for the editor"). Returns plain problems,
        // none when the road is fine.
        public static List<string> Check(StoredRoad r)
        {
            var bad = new List<string>();
            int n = r.Rows == null ? 0 : r.N;
            if (n < 3) { bad.Add(S.Get("rule.rows")); return bad; }
            // every row: five points on one line, square to the road. The road's edges and centre lie on one line;
            // the outer verge points point the same way within a few degrees (the game's own tracks bend them a
            // little where the verge widens).
            int crooked = -1, skew = -1;
            for (int i = 0; i < n && (crooked < 0 || skew < 0); i++)
            {
                var row = r.Rows[i];
                double ax = row[9] - row[3], az = row[11] - row[5], w = Math.Sqrt(ax * ax + az * az);
                if (w < 0.5) { if (crooked < 0) crooked = i; continue; }
                ax /= w; az /= w;
                double mid = Math.Abs((row[6] - row[3]) * az - (row[8] - row[5]) * ax);
                if (mid > Math.Max(0.1, 0.01 * w) && crooked < 0) crooked = i;
                double[] vx = { row[3] - row[0], row[12] - row[9] }, vz = { row[5] - row[2], row[14] - row[11] };
                for (int k = 0; k < 2; k++)
                {
                    double vl = Math.Sqrt(vx[k] * vx[k] + vz[k] * vz[k]);
                    if (vl > 0.05 && Math.Abs(vx[k] * az - vz[k] * ax) / vl > 0.17 && crooked < 0) crooked = i;   // about 10 degrees
                }
                int a = i > 0 ? i - 1 : (r.Closed ? n - 2 : 0), b = i < n - 1 ? i + 1 : (r.Closed ? 1 : n - 1);
                double tx = r.Rows[b][6] - r.Rows[a][6], tz = r.Rows[b][8] - r.Rows[a][8], tl = Math.Sqrt(tx * tx + tz * tz);
                if (tl < 1e-6) continue;
                if (Math.Abs((ax * tx + az * tz) / tl) > 0.1 && skew < 0) skew = i;
            }
            if (crooked >= 0) bad.Add(string.Format(S.Get("rule.line"), crooked));
            if (skew >= 0) bad.Add(string.Format(S.Get("rule.square"), skew));
            // a loop ends on the row it starts with
            if (r.Closed)
                for (int k = 0; k < 15; k++)
                    if (Math.Abs(r.Rows[n - 1][k] - r.Rows[0][k]) > 0.001) { bad.Add(S.Get("rule.loop")); break; }
            // the pieces cover every row, one after another
            bool segs = r.Segments.Count > 0 && r.Segments[0].Start == 0;
            for (int i = 0; segs && i < r.Segments.Count; i++)
            {
                var s = r.Segments[i];
                if (s.Points < 2) segs = false;
                else if (i > 0 && s.Start != r.Segments[i - 1].Start + r.Segments[i - 1].Points - 1) segs = false;
            }
            if (segs) { var last = r.Segments[r.Segments.Count - 1]; segs = last.Start + last.Points - 1 == n - 1; }
            if (!segs) bad.Add(S.Get("rule.segments"));
            // the stored length is the centre line's
            double L = r.Cumulative()[n - 1];
            if (Math.Abs(r.Length - L) > Math.Max(0.5, L * 0.0005))
                bad.Add(string.Format(S.Get("rule.length"), r.Length.ToString("0.0"), L.ToString("0.0")));
            double end = r.Length + 0.5;
            if (r.StartDistance < -0.01 || r.StartDistance > end || r.GoalDistance < -0.01 || r.GoalDistance > end) bad.Add(S.Get("rule.start"));
            // units the scenery has, one after another from 0 to the end; those on top of them start on the road (on a loop
            // the game's own tracks let them run on past the line)
            var run = Units.Run(r);
            bool inside = Units.Fit(r);
            foreach (var z in r.Zones)
                if (!run.Contains(z) && (z.Start < -0.5 || z.End < z.Start || (r.Closed ? z.Start > end || z.End - z.Start > r.Length : z.End > end))) inside = false;
            bool tiled = run.Count > 0 && Math.Abs(run[0].Start) <= 0.5 && Math.Abs(run[run.Count - 1].End - r.Length) <= 1.0;
            for (int i = 1; tiled && i < run.Count; i++) if (Math.Abs(run[i].Start - run[i - 1].End) > 0.5) tiled = false;
            if (!tiled || !inside) bad.Add(S.Get("rule.zones"));
            // section bounds rise and lie inside the road
            double prev = 0;
            foreach (var bnd in r.SectionBounds)
            {
                if (bnd <= prev || bnd >= r.Length) { bad.Add(S.Get("rule.bounds")); break; }
                prev = bnd;
            }
            // one way: the start lies in the first unit, the finish in the last, neither at the road's very end
            if (!r.Closed && (r.StartDistance < 5 || r.GoalDistance > r.Length - 5 || r.GoalDistance <= r.StartDistance)) bad.Add(S.Get("rule.p2p"));
            return bad;
        }

        // Before anything is written: stop with a plain message when the road breaks a rule.
        public static void Require(StoredRoad r)
        {
            var bad = Check(r);
            if (bad.Count > 0) throw new InvalidOperationException(string.Format(S.Get("err.rules"), bad[0]));
        }
    }
}
