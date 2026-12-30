// GT5 Course Maker: the track as the editor keeps it. The names follow the game's own classes:
// CoursePathway (title, author, scenery, the stored road) and CourseGenerateParam (kind, lengthType, lengthy,
// seed, useRandomSeed, weather, startDateTime and the sections, each with width, curvy, sharpness and
// bank_angularity, all from 0 to 1 as the game keeps them).
// A project is saved as a .gt5track file: plain JSON, readable in any text editor.
using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Web.Script.Serialization;

namespace Gt5CourseMaker
{
    // What a player reads about a track, and what a project file notes down.
    class TrackStats
    {
        public double Length, LongestStraight, HeightDiff, MaxGrade, MinRadius; public int Corners;
        public static TrackStats Of(StoredRoad r)
        {
            var s = new TrackStats { Length = r.Length }; double lo = double.MaxValue, hi = double.MinValue; var cum = r.Cumulative();
            for (int i = 0; i < r.N; i++) { lo = Math.Min(lo, r.Rows[i][7]); hi = Math.Max(hi, r.Rows[i][7]); if (i > 0 && cum[i] - cum[i - 1] > 0.5) s.MaxGrade = Math.Max(s.MaxGrade, Math.Abs(r.Rows[i][7] - r.Rows[i - 1][7]) / (cum[i] - cum[i - 1])); }
            s.HeightDiff = hi - lo;
            foreach (var g in r.Segments)
            {
                int a = Math.Max(0, Math.Min(r.N - 1, g.Start)), b = Math.Max(0, Math.Min(r.N - 1, g.Start + g.Points - 1));
                if (g.Radius == 0) s.LongestStraight = Math.Max(s.LongestStraight, cum[b] - cum[a]); else { s.Corners++; s.MinRadius = s.MinRadius == 0 ? Math.Abs(g.Radius) : Math.Min(s.MinRadius, Math.Abs(g.Radius)); }
            }
            return s;
        }
    }

    static class Limits
    {
        public const int MinSections = 2, MaxSections = 12;
        public const int LengthTypes = 4, Weathers = 4;
        // The preview's road width for the game's 0..1 width (0.5 is about 14 m in a track the game made).
        public static double WidthMetres(double w) { return 9.4 + 10 * w; }
        // The preview's length for the game's length settings (a lengthType 0, lengthy 0.5 circuit came out at 4.6 km).
        public static double PreviewKm(int type, double lengthy) { return Math.Max(1.5, Math.Min(13, 3.0 + 3.25 * lengthy + 3.0 * type)); }
    }

    class SectionParam
    {
        public double Width = 0.5, Curvy = 0.5, Sharpness = 0.5, Bank = 0.5;   // 0..1, as the game keeps them
        public SectionParam Clone() { return (SectionParam)MemberwiseClone(); }
    }

    class TrackProject
    {
        public string Title = "", Author = "";
        public string Theme = "toscana";            // the place it lies in (Theme.cs)
        public bool Circuit = true;                 // kind: GENERATOR_CIRCUIT (0), else GENERATOR_RALLY (point to point)
        public int LengthType;
        public double Lengthy = 0.5;
        public uint Seed = 1;
        public bool UseRandomSeed;
        public int Weather = 1;
        public uint StartDateTime = PackTime(new DateTime(2010, 11, 2, 14, 0, 0));
        public List<SectionParam> Sections = new List<SectionParam>();
        public StoredRoad Road;                     // the road itself, when the track has one (from the game, or made editable here)
        public string Origin = "";                  // "BCES00569/course0001": the game track it was opened from

        public static TrackProject NewDefault(uint seed)
        {
            var p = new TrackProject();
            p.Seed = seed;
            var r = new Rng(seed * 2654435761u + 7);
            for (int i = 0; i < 5; i++)
            {
                var s = new SectionParam();
                s.Curvy = Math.Round(0.25 + r.Next() * 0.5, 2);
                s.Sharpness = Math.Round(0.2 + r.Next() * 0.5, 2);
                s.Bank = Math.Round(r.Next() * 0.6, 2);
                p.Sections.Add(s);
            }
            return p;
        }

        public double PreviewKm { get { return Limits.PreviewKm(LengthType, Lengthy); } }

        // The game's packed time: year-1970 (6 bits), month (4), day (5), hour (5), minute (6), second (6).
        public static uint PackTime(DateTime t)
        {
            return (uint)(((t.Year - 1970) & 63) << 26 | (t.Month & 15) << 22 | (t.Day & 31) << 17 | (t.Hour & 31) << 12 | (t.Minute & 63) << 6 | (t.Second & 63));
        }
        public int StartMinutes
        {
            get { return (int)((StartDateTime >> 12) & 31) * 60 + (int)((StartDateTime >> 6) & 63); }
            set
            {
                int h = Math.Max(0, Math.Min(23, value / 60)), m = Math.Max(0, Math.Min(59, value % 60));
                StartDateTime = (StartDateTime & ~(uint)((31 << 12) | (63 << 6) | 63)) | (uint)(h << 12) | (uint)(m << 6);
            }
        }

        // A copy for Undo. The road is shared: roads are never changed in place.
        public TrackProject Clone()
        {
            var c = (TrackProject)MemberwiseClone();
            c.Sections = new List<SectionParam>();
            foreach (var s in Sections) c.Sections.Add(s.Clone());
            return c;
        }

        // Everything but the road, to tell whether an edit changed anything.
        public string Key()
        {
            var sb = new StringBuilder();
            sb.Append(Title).Append('\u0001').Append(Author).Append('\u0001').Append(Theme).Append('|').Append(Circuit).Append('|').Append(LengthType)
              .Append('|').Append(Lengthy.ToString("R")).Append('|').Append(Seed).Append('|').Append(UseRandomSeed).Append('|').Append(Weather)
              .Append('|').Append(StartDateTime).Append('|').Append(Origin);
            foreach (var s in Sections) sb.Append('|').Append(s.Width.ToString("R")).Append(',').Append(s.Curvy.ToString("R")).Append(',').Append(s.Sharpness.ToString("R")).Append(',').Append(s.Bank.ToString("R"));
            return sb.ToString();
        }

        // ---- JSON (.gt5track) -------------------------------------------------------------------------------
        public string ToJson(TrackStats st)
        {
            var w = new JsonWriter();
            w.Begin();
            w.Str("format", "gt5track"); w.Num("version", 2); w.Str("app", "GT5 Course Maker " + Program.Version);
            w.Obj("pathway");
            w.Str("title", Title); w.Str("author", Author); w.Str("previewScenery", Theme); w.Str("origin", Origin);
            if (st != null)
            {
                w.Num("length", Math.Round(st.Length, 1)); w.Num("heightDiff", Math.Round(st.HeightDiff, 1));
                w.Num("longestStraight", Math.Round(st.LongestStraight, 1)); w.Num("cornerNum", st.Corners);
            }
            w.End();
            w.Obj("generateParam");
            w.Str("kind", Circuit ? "GENERATOR_CIRCUIT" : "GENERATOR_RALLY");
            w.Num("lengthType", LengthType); w.Num("lengthy", Lengthy);
            w.Num("seed", Seed); w.Bool("useRandomSeed", UseRandomSeed);
            w.Num("weather", Weather); w.Num("startDateTime", StartDateTime);
            w.Arr("sections");
            foreach (var s in Sections)
            {
                w.Item();
                w.Num("width", s.Width); w.Num("curvy", s.Curvy); w.Num("sharpness", s.Sharpness); w.Num("bank_angularity", s.Bank);
                w.End();
            }
            w.EndArr();
            w.End();
            if (Road != null) WriteRoad(w, Road);
            w.End();
            return w.ToString();
        }

        static void WriteRoad(JsonWriter w, StoredRoad r)
        {
            w.Obj("road");
            w.Num("flags", r.Flags); w.Str("templateCourseCode", "0x" + r.TemplateCode.ToString("X16")); w.Num("length", r.Length);
            w.Num("unknownDc", r.UnknownDc); w.Num("datetime", r.DateTime);
            w.Num("startDistance", r.StartDistance); w.Num("goalDistance", r.GoalDistance);
            w.Num("pathwayVersion", r.Version); w.Num("paramVersion", r.ParamVersion); w.Bool("hasParams", r.HasParams);
            w.Bool("fromPreview", r.FromPreview); w.Bool("edited", r.Edited);
            if (r.Circuit != null) w.Str("circuit", r.Circuit);
            w.Str("frame", Hex(new[] { r.FrameTag, r.FrameSub }) + "/" + Hex(r.FrameTail));
            if (r.PayloadTail != null) w.Str("payloadTail", Hex(r.PayloadTail));
            w.Floats("sectionBounds", r.SectionBounds);
            w.Arr("segments");
            foreach (var s in r.Segments) w.Inline(new double[] { s.Points, s.Start, s.Radius });
            w.EndArr();
            w.Arr("zones");
            foreach (var z in r.Zones) w.Inline(new double[] { z.Kind, z.Start, z.End });
            w.EndArr();
            w.Arr("vec94");
            foreach (var q in r.Vec94) w.Inline(new double[] { q[0], q[1], q[2], q[3] });
            w.EndArr();
            w.Arr("rows");
            foreach (var row in r.Rows) w.InlineF(row);
            w.EndArr();
            w.End();
        }

        static string Hex(byte[] b) { var sb = new StringBuilder(); foreach (var x in b) sb.Append(x.ToString("x2")); return sb.ToString(); }
        static byte[] Unhex(string s)
        {
            var b = new byte[s.Length / 2];
            for (int i = 0; i < b.Length; i++) b[i] = byte.Parse(s.Substring(i * 2, 2), NumberStyles.HexNumber);
            return b;
        }

        public static TrackProject FromJson(string json)
        {
            var root = new JavaScriptSerializer { MaxJsonLength = 256 * 1024 * 1024 }.DeserializeObject(json) as Dictionary<string, object>;
            if (root == null || Get(root, "format") as string != "gt5track") throw new InvalidDataException(S.Get("err.notproject"));
            var p = new TrackProject();
            var pw = Get(root, "pathway") as Dictionary<string, object>;
            if (pw != null)
            {
                p.Title = Str(pw, "title", ""); p.Author = Str(pw, "author", "");
                p.Theme = Gt5CourseMaker.Theme.Find(Str(pw, "previewScenery", "toscana")).Code;
                p.Origin = Str(pw, "origin", "");
            }
            var gp = Get(root, "generateParam") as Dictionary<string, object>;
            if (gp != null)
            {
                p.Circuit = Str(gp, "kind", "GENERATOR_CIRCUIT") != "GENERATOR_RALLY";
                p.LengthType = (int)Clamp(Num(gp, "lengthType", 0), 0, Limits.LengthTypes - 1);
                p.Lengthy = Clamp(Num(gp, "lengthy", 0.5), 0, 1);
                p.Seed = (uint)Clamp(Num(gp, "seed", 1), 0, uint.MaxValue);
                p.UseRandomSeed = Get(gp, "useRandomSeed") is bool && (bool)Get(gp, "useRandomSeed");
                var wx = Get(gp, "weather");
                p.Weather = wx is string ? 1 : (int)Clamp(Num(gp, "weather", 1), 0, Limits.Weathers - 1);
                var t = Get(gp, "startDateTime");
                if (t is string)
                {
                    int hh, mm; var parts = ((string)t).Split(':');
                    if (parts.Length >= 2 && int.TryParse(parts[0], out hh) && int.TryParse(parts[1], out mm)) p.StartMinutes = hh * 60 + mm;
                }
                else if (t != null) p.StartDateTime = (uint)Clamp(Num(gp, "startDateTime", p.StartDateTime), 0, uint.MaxValue);
                var secs = Get(gp, "sections") as IList;
                if (secs != null)
                    foreach (var o in secs)
                    {
                        var d = o as Dictionary<string, object>;
                        if (d == null || p.Sections.Count >= Limits.MaxSections) continue;
                        var s = new SectionParam();
                        double wd = Num(d, "width", 0.5);
                        s.Width = Clamp(wd > 1.5 ? (wd - 9.4) / 10 : wd, 0, 1);      // version 1 files kept metres
                        s.Curvy = Clamp(Num(d, "curvy", 0.5), 0, 1);
                        s.Sharpness = Clamp(Num(d, "sharpness", 0.5), 0, 1);
                        s.Bank = Clamp(Num(d, "bank_angularity", 0.5), 0, 1);
                        p.Sections.Add(s);
                    }
            }
            while (p.Sections.Count < Limits.MinSections) p.Sections.Add(new SectionParam());
            var rd = Get(root, "road") as Dictionary<string, object>;
            if (rd != null) p.Road = ReadRoad(rd);
            return p;
        }

        static StoredRoad ReadRoad(Dictionary<string, object> d)
        {
            var r = new StoredRoad();
            r.Flags = (uint)Num(d, "flags", 1);
            string code = Str(d, "templateCourseCode", "0x0000002900000101");
            r.TemplateCode = ulong.Parse(code.StartsWith("0x") ? code.Substring(2) : code, NumberStyles.HexNumber);
            r.Length = (float)Num(d, "length", 0);
            r.UnknownDc = (uint)Num(d, "unknownDc", 1); r.DateTime = (uint)Num(d, "datetime", 0);
            r.StartDistance = (float)Num(d, "startDistance", 0); r.GoalDistance = (float)Num(d, "goalDistance", 0);
            r.Version = (uint)Num(d, "pathwayVersion", PwyFormat.CurrentVersion); r.ParamVersion = (uint)Num(d, "paramVersion", PwyFormat.CurrentVersion);
            r.HasParams = !(Get(d, "hasParams") is bool) || (bool)Get(d, "hasParams");
            r.FromPreview = Get(d, "fromPreview") is bool && (bool)Get(d, "fromPreview");
            r.Edited = Get(d, "edited") is bool && (bool)Get(d, "edited");
            r.Circuit = Get(d, "circuit") as string;
            var fr = Str(d, "frame", "0a06/00").Split('/');
            var tags = Unhex(fr[0]);
            if (tags.Length == 2) { r.FrameTag = tags[0]; r.FrameSub = tags[1]; }
            r.FrameTail = fr.Length > 1 ? Unhex(fr[1]) : new byte[] { 0 };
            if (Get(d, "payloadTail") is string) r.PayloadTail = Unhex((string)Get(d, "payloadTail"));
            foreach (var v in Nums(Get(d, "sectionBounds"))) r.SectionBounds.Add((float)v);
            foreach (var o in (Get(d, "segments") as IList) ?? new object[0])
            {
                var a = Nums(o);
                if (a.Count == 3) r.Segments.Add(new RoadSegment { Points = (int)a[0], Start = (int)a[1], Radius = (float)a[2] });
            }
            foreach (var o in (Get(d, "zones") as IList) ?? new object[0])
            {
                var a = Nums(o);
                if (a.Count == 3) r.Zones.Add(new RoadZone { Kind = (uint)a[0], Start = (float)a[1], End = (float)a[2] });
            }
            foreach (var o in (Get(d, "vec94") as IList) ?? new object[0])
            {
                var a = Nums(o);
                if (a.Count == 4) r.Vec94.Add(new[] { (float)a[0], (float)a[1], (float)a[2], (float)a[3] });
            }
            var rows = new List<float[]>();
            foreach (var o in (Get(d, "rows") as IList) ?? new object[0])
            {
                var a = Nums(o);
                if (a.Count != 15) throw new InvalidDataException(S.Get("err.notproject"));
                var row = new float[15];
                for (int k = 0; k < 15; k++) row[k] = (float)a[k];
                rows.Add(row);
            }
            if (rows.Count < 2) throw new InvalidDataException(S.Get("err.notproject"));
            r.Rows = rows.ToArray();
            if (r.Closed) r.Rows[r.N - 1] = r.Rows[0];
            return r;
        }

        static List<double> Nums(object o)
        {
            var l = new List<double>();
            var list = o as IList;
            if (list == null) return l;
            foreach (var v in list) { try { l.Add(ToD(v)); } catch { l.Add(0); } }
            return l;
        }
        // JavaScriptSerializer hands numbers back as decimal, and decimal -> double in .NET Framework is not always the
        // nearest double: going through the text is, so a number written with "R" reads back exactly.
        internal static double ToD(object o)
        {
            if (o is decimal) return double.Parse(((decimal)o).ToString(CultureInfo.InvariantCulture), NumberStyles.Float, CultureInfo.InvariantCulture);
            return Convert.ToDouble(o, CultureInfo.InvariantCulture);
        }
        static object Get(Dictionary<string, object> d, string k) { object o; return d.TryGetValue(k, out o) ? o : null; }
        static string Str(Dictionary<string, object> d, string k, string def) { var o = Get(d, k) as string; return o ?? def; }
        static double Num(Dictionary<string, object> d, string k, double def)
        {
            var o = Get(d, k);
            if (o == null) return def;
            try { return ToD(o); } catch { return def; }
        }
        static double Clamp(double v, double a, double b) { return double.IsNaN(v) ? a : Math.Max(a, Math.Min(b, v)); }
    }

    // Indented JSON, so a project file reads well in a text editor (long number lists stay on one line each).
    class JsonWriter
    {
        readonly StringBuilder sb = new StringBuilder();
        readonly Stack<bool> first = new Stack<bool>();
        int depth;

        void Key(string k)
        {
            bool f = first.Pop(); first.Push(false);
            if (!f) sb.Append(',');
            sb.Append('\n').Append(' ', depth * 2);
            if (k != null) sb.Append(Quote(k)).Append(": ");
        }
        public void Begin() { sb.Append('{'); first.Push(true); depth++; }
        public void Obj(string k) { Key(k); sb.Append('{'); first.Push(true); depth++; }
        public void Item() { Key(null); sb.Append('{'); first.Push(true); depth++; }
        public void End() { depth--; bool empty = first.Pop(); if (!empty) sb.Append('\n').Append(' ', depth * 2); sb.Append('}'); }
        public void Arr(string k) { Key(k); sb.Append('['); first.Push(true); depth++; }
        public void EndArr() { depth--; bool empty = first.Pop(); if (!empty) sb.Append('\n').Append(' ', depth * 2); sb.Append(']'); }
        public void Str(string k, string v) { Key(k); sb.Append(Quote(v ?? "")); }
        public void Num(string k, double v) { Key(k); sb.Append(N(v)); }
        public void Bool(string k, bool v) { Key(k); sb.Append(v ? "true" : "false"); }
        public void Floats(string k, List<float> v)
        {
            Key(k); sb.Append('[');
            for (int i = 0; i < v.Count; i++) { if (i > 0) sb.Append(", "); sb.Append(v[i].ToString("R", CultureInfo.InvariantCulture)); }
            sb.Append(']');
        }
        public void Inline(double[] v)
        {
            Key(null); sb.Append('[');
            for (int i = 0; i < v.Length; i++) { if (i > 0) sb.Append(", "); sb.Append(((float)v[i]).ToString("R", CultureInfo.InvariantCulture)); }
            sb.Append(']');
        }
        public void InlineF(float[] v)
        {
            Key(null); sb.Append('[');
            for (int i = 0; i < v.Length; i++) { if (i > 0) sb.Append(','); sb.Append(v[i].ToString("R", CultureInfo.InvariantCulture)); }
            sb.Append(']');
        }
        static string N(double v) { return v.ToString("R", CultureInfo.InvariantCulture); }
        public override string ToString() { return sb.ToString() + "\n"; }

        public static string Quote(string s)
        {
            var b = new StringBuilder("\"");
            foreach (char c in s)
            {
                if (c == '"') b.Append("\\\"");
                else if (c == '\\') b.Append("\\\\");
                else if (c == '\n') b.Append("\\n");
                else if (c == '\r') b.Append("\\r");
                else if (c == '\t') b.Append("\\t");
                else if (c < 32) b.Append("\\u").Append(((int)c).ToString("x4"));
                else b.Append(c);
            }
            return b.Append('"').ToString();
        }
    }

    // A small, fixed random number generator, so a seed gives the same preview on every PC and every version
    // of Windows (System.Random's sequence is not promised to stay the same).
    class Rng
    {
        uint a, b, c, d;
        public Rng(uint seed)
        {
            a = 0xF1EA5EED; b = c = d = seed ^ 0x9E3779B9;
            for (int i = 0; i < 20; i++) NextU();
        }
        public uint NextU()
        {
            uint e = a - ((b << 27) | (b >> 5));
            a = b ^ ((c << 17) | (c >> 15));
            b = c + d; c = d + e; d = e + a;
            return d;
        }
        public double Next() { return NextU() / 4294967296.0; }
        public double Range(double lo, double hi) { return lo + (hi - lo) * Next(); }
        public static uint Mix(uint x, uint y)
        {
            uint h = x * 0x85EBCA6B ^ (y + 0x9E3779B9 + (x << 6) + (x >> 2));
            h ^= h >> 16; h *= 0x7FEB352D; h ^= h >> 15; h *= 0x846CA68B; h ^= h >> 16;
            return h;
        }
    }
}
