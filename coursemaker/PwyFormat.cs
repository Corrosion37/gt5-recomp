// GT5 Course Maker: the game's own track file (hdd0\game\<title id>\USRDIR\course\courseNNNN.pwy).
//
// Three layers, outermost first (worked out from the game's own code):
//   1. The cipher the game puts on every file in its USRDIR data: byte p of the file is XORed with
//      T17[p%17] ^ T19[p%19] ^ T23[p%23] ^ T29[p%29]. The four tables come from a key (a text and four
//      numbers) that differs by region; the game's own program (GT5\input\EBOOT.elf) holds it.
//   2. A small frame: 0x0E, u32 size, two tag bytes, u32 n, n bytes, a trailing byte.
//   3. The CoursePathway, big-endian: title, author, scenery, length, the stored road (rows of five points
//      across the road), its segments and zones, and the CourseGenerateParam the game's Course Maker made it from.
// Reading and writing an unchanged file gives the same bytes back (--selftest checks it).
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace Gt5CourseMaker
{
    class PwyKey
    {
        public string Text; public uint[] Words; public string Name;
        public string TitleId;   // an EBOOT's key: the title ID next to it in the boot settings (null if not found)
        public PwyKey(string name, string text, uint w0, uint w1, uint w2, uint w3) { Name = name; Text = text; Words = new[] { w0, w1, w2, w3 }; }
    }

    static class PwyFormat
    {
        public static bool CanRead { get { return true; } }
        public static bool CanWrite { get { return true; } }
        public const uint PathwayMagic = 0x35595750, ParamMagic = 0x35504743, CurrentVersion = 0x50000;

        // The keys of the European and Asian games; any other region's comes from its own EBOOT.elf.
        static readonly PwyKey Eu = new PwyKey("eu", "KALAHARI-37863889", 0x2DEE26A7, 0x412D99F5, 0x883C94E9, 0x0F1A7069);
        static readonly PwyKey Asia = new PwyKey("asia", "TAKLAMAKAN-63706075", 0x93783D89, 0x33D56FB5, 0xE7701B43, 0x6032AD93);
        static PwyKey ebootKey; static bool ebootTried;

        static List<PwyKey> Keys()
        {
            var l = new List<PwyKey>();
            lock (streams) if (!ebootTried)          // (a picture of a track is read beside the window's thread)
            {
                ebootTried = true;
                try
                {
                    if (GameStore.Gt5Dir != null)
                        foreach (var p in new[] { Path.Combine(Path.Combine(GameStore.Gt5Dir, "input"), "EBOOT.elf"),
                                                  Path.Combine(Path.Combine(Path.GetDirectoryName(GameStore.Gt5Dir) ?? "", "input"), "EBOOT.elf") })
                            if (File.Exists(p)) { ebootKey = KeyFromEboot(p); if (ebootKey != null) break; }
                }
                catch { ebootKey = null; }
            }
            if (ebootKey != null) l.Add(ebootKey);
            l.Add(Eu); l.Add(Asia);
            return l;
        }

        // ---- layer 1 ------------------------------------------------------------------------------------------
        static readonly int[] Lens = { 17, 19, 23, 29 };
        static readonly uint[] Masks = { 0x1FFFF, 0x7FFFF, 0x7FFFFF, 0x1FFFFFFF };
        static uint[] crcMsb;
        static readonly Dictionary<string, byte[]> streams = new Dictionary<string, byte[]>();

        static uint CrcMsb(uint c, byte[] data)
        {
            if (crcMsb == null)
            {
                var t = new uint[256];
                for (uint i = 0; i < 256; i++)
                {
                    uint x = i << 24;
                    for (int k = 0; k < 8; k++) x = (x & 0x80000000u) != 0 ? (x << 1) ^ 0x04C11DB7u : x << 1;
                    t[i] = x;
                }
                crcMsb = t;
            }
            foreach (byte b in data) c = (c << 8) ^ crcMsb[(c >> 24) ^ b];
            return c;
        }
        static uint MulX(uint x, uint poly)
        {
            for (int i = 0; i < 32; i++) { bool top = (x & 0x80000000u) != 0; x <<= 1; if (top) x ^= poly; }
            return x;
        }
        static byte[] Stream(PwyKey key)
        {
            byte[] ks;
            string id = key.Text + "/" + key.Words[0];
            if (streams.TryGetValue(id, out ks)) return ks;
            uint h = ~CrcMsb(0, Encoding.ASCII.GetBytes(key.Text));
            var tables = new byte[4][];
            for (int i = 0; i < 4; i++)
            {
                h = ~MulX(h, key.Words[i]);
                uint x = h & Masks[i];
                int n = Lens[i];
                var t = new byte[n];
                for (int k = 0; k < n; k++) { t[k] = (byte)x; x = ((x & 0xFF) << (n - 8)) | (x >> 8); }
                tables[i] = t;
            }
            ks = new byte[17 * 19 * 23 * 29];
            for (int p = 0; p < ks.Length; p++)
                ks[p] = (byte)(tables[0][p % 17] ^ tables[1][p % 19] ^ tables[2][p % 23] ^ tables[3][p % 29]);
            streams[id] = ks;
            return ks;
        }
        // The same both ways: XOR with the key stream at the byte's place in the file.
        public static byte[] Crypt(byte[] data, PwyKey key)
        {
            var ks = Stream(key);
            var o = new byte[data.Length];
            for (int p = 0; p < data.Length; p++) o[p] = (byte)(data[p] ^ ks[p % ks.Length]);
            return o;
        }

        // The key in a decrypted EBOOT.elf: found through its pointer to the "GT.VOL" text, as the game's boot
        // settings are {key*, "BCES-00569", "BCES00569", "GT.VOL", ...} and the key {char* text, u32* 4 numbers}.
        public static PwyKey KeyFromEboot(string path)
        {
            byte[] d = File.ReadAllBytes(path);
            if (d.Length < 0x40 || d[0] != 0x7F || d[1] != (byte)'E') return null;
            ulong phoff = Be64(d, 0x20);
            int es = (int)Be16(d, 0x36), n = (int)Be16(d, 0x38);
            var segs = new List<ulong[]>();
            for (int i = 0; i < n; i++)
            {
                int o = (int)phoff + i * es;
                if (Be32(d, o) == 1) segs.Add(new[] { Be64(d, o + 16), Be64(d, o + 8), Be64(d, o + 32) });   // va, offset, file size
            }
            Func<ulong, int, int> at = delegate(ulong va, int k)
            {
                foreach (var s in segs) if (s[0] <= va && va + (ulong)k <= s[0] + s[2]) return (int)(s[1] + va - s[0]);
                return -1;
            };
            Func<int, ulong> vaOf = delegate(int off)
            {
                foreach (var s in segs) if ((ulong)off >= s[1] && (ulong)off < s[1] + s[2]) return s[0] + (ulong)off - s[1];
                return 0;
            };
            var pat = Encoding.ASCII.GetBytes("\0GT.VOL\0");
            for (int i = Find(d, pat, 0); i >= 0; i = Find(d, pat, i + 1))
            {
                ulong sva = vaOf(i + 1);
                if (sva == 0) continue;
                var p4 = new[] { (byte)(sva >> 24), (byte)(sva >> 16), (byte)(sva >> 8), (byte)sva };
                for (int j = Find(d, p4, 0); j >= 0; j = Find(d, p4, j + 1))
                {
                    if (j % 4 != 0) continue;
                    int kp = at(vaOf(j) - 12, 4);
                    if (kp < 0) continue;
                    int ko = at(Be32(d, kp), 8);
                    if (ko < 0) continue;
                    int so = at(Be32(d, ko), 64), wo = at(Be32(d, ko + 4), 16);
                    if (so < 0 || wo < 0) continue;
                    int e = so; while (e < so + 64 && d[e] != 0) e++;
                    string text = Encoding.ASCII.GetString(d, so, e - so);
                    if (text.Length < 4) continue;
                    var key = new PwyKey("eboot", text, Be32(d, wo), Be32(d, wo + 4), Be32(d, wo + 8), Be32(d, wo + 12));
                    // the title ID ("BCES00569") is the setting just before "GT.VOL"
                    int tp = at(vaOf(j) - 4, 4), to = tp < 0 ? -1 : at(Be32(d, tp), 9);
                    if (to >= 0)
                    {
                        string tid = Encoding.ASCII.GetString(d, to, 9);
                        if (System.Text.RegularExpressions.Regex.IsMatch(tid, "^[A-Z]{4}[0-9]{5}$")) key.TitleId = tid;
                    }
                    return key;
                }
            }
            return null;
        }
        static int Find(byte[] d, byte[] p, int from)
        {
            for (int i = from; i <= d.Length - p.Length; i++)
            {
                int k = 0;
                while (k < p.Length && d[i + k] == p[k]) k++;
                if (k == p.Length) return i;
            }
            return -1;
        }
        static uint Be16(byte[] d, int o) { return (uint)(d[o] << 8 | d[o + 1]); }
        static uint Be32(byte[] d, int o) { return (uint)(d[o] << 24 | d[o + 1] << 16 | d[o + 2] << 8 | d[o + 3]); }
        static ulong Be64(byte[] d, int o) { return (ulong)Be32(d, o) << 32 | Be32(d, o + 4); }

        // ---- reading ----------------------------------------------------------------------------------------------
        public static TrackProject Read(string path)
        {
            PwyKey used;
            return Parse(Decrypt(File.ReadAllBytes(path), out used));
        }

        // Tries each key: the right one gives the frame's first byte and its size.
        public static byte[] Decrypt(byte[] raw, out PwyKey used)
        {
            foreach (var k in Keys())
            {
                if (raw.Length < 12) break;
                byte b0 = (byte)(raw[0] ^ Stream(k)[0]);
                if (b0 != 0x0E) continue;
                var plain = Crypt(raw, k);
                if (Be32(plain, 1) == (uint)(plain.Length - 1)) { used = k; return plain; }
            }
            used = null;
            throw new NotSupportedException(S.Get("err.pwykey"));
        }

        class Rd
        {
            readonly byte[] b; public int O;
            public Rd(byte[] d, int o) { b = d; O = o; }
            public uint U32() { uint v = Be32(b, O); O += 4; return v; }
            public ulong U64() { ulong v = Be64(b, O); O += 8; return v; }
            public float F32() { var t = new byte[] { b[O + 3], b[O + 2], b[O + 1], b[O] }; O += 4; return BitConverter.ToSingle(t, 0); }
            public string Str()
            {
                int n = (int)U32();
                if (n < 0 || (long)O + n > b.Length) throw new InvalidDataException("text");
                string s = Encoding.UTF8.GetString(b, O, n);
                O += n + ((4 - n % 4) % 4);
                return s;
            }
            public int Left { get { return b.Length - O; } }
        }

        public static TrackProject Parse(byte[] plain)
        {
            if (plain.Length < 12 || plain[0] != 0x0E) throw new InvalidDataException(S.Get("err.notpwy"));
            var road = new StoredRoad();
            road.FrameTag = plain[5]; road.FrameSub = plain[6];
            int n = (int)Be32(plain, 7);
            if (n < 0 || 11L + n > plain.Length) throw new InvalidDataException(S.Get("err.notpwy"));
            road.FrameTail = new byte[plain.Length - 11 - n];
            Array.Copy(plain, 11 + n, road.FrameTail, 0, road.FrameTail.Length);
            var payload = new byte[n];
            Array.Copy(plain, 11, payload, 0, n);
            var r = new Rd(payload, 0);
            if (r.U32() != PathwayMagic) throw new InvalidDataException(S.Get("err.notpwy"));
            road.Version = r.U32();
            road.Flags = r.U32();
            road.TemplateCode = r.U64();
            road.Length = r.F32();
            var p = new TrackProject();
            p.Title = r.Str(); p.Author = r.Str();
            road.UnknownDc = r.U32();
            road.DateTime = r.U32();
            road.StartDistance = r.F32(); road.GoalDistance = r.F32();
            int rows = (int)r.U32();
            // Each count is checked against what is left (in 64 bits, so a damaged count can't wrap around).
            Action<int, int> fits = delegate(int count, int each) { if (count < 0 || (long)count * each > r.Left) throw new InvalidDataException(S.Get("err.notpwy")); };
            if (rows < 2) throw new InvalidDataException(S.Get("err.notpwy"));
            fits(rows, 60);
            road.Rows = new float[rows][];
            for (int i = 0; i < rows; i++) { var row = new float[15]; for (int k = 0; k < 15; k++) row[k] = r.F32(); road.Rows[i] = row; }
            int segs = (int)r.U32(); fits(segs, 12);
            for (int i = 0; i < segs; i++) road.Segments.Add(new RoadSegment { Points = (int)r.U32(), Start = (int)r.U32(), Radius = r.F32() });
            int v94 = (int)r.U32(); fits(v94, 16);
            for (int i = 0; i < v94; i++) road.Vec94.Add(new[] { r.F32(), r.F32(), r.F32(), r.F32() });
            int nb = (int)r.U32(); fits(nb, 4);
            for (int i = 0; i < nb; i++) road.SectionBounds.Add(r.F32());
            int nz = (int)r.U32(); fits(nz, 12);
            for (int i = 0; i < nz; i++) road.Zones.Add(new RoadZone { Kind = r.U32(), Start = r.F32(), End = r.F32() });
            uint m = r.U32();
            if (m == ParamMagic)
            {
                road.ParamVersion = r.U32();
                p.Circuit = r.U32() == 0;
                p.Seed = r.U32();
                p.LengthType = (int)r.U32();
                p.Lengthy = r.F32();
                p.UseRandomSeed = r.U32() != 0;
                p.Weather = (int)r.U32();
                p.StartDateTime = r.U32();
                int ns = (int)r.U32(); fits(ns, 16);
                p.Sections.Clear();
                for (int i = 0; i < ns; i++) p.Sections.Add(new SectionParam { Width = r.F32(), Curvy = r.F32(), Sharpness = r.F32(), Bank = r.F32() });
                road.HasParams = true;
            }
            else if (m == 0) { road.HasParams = false; p.Circuit = road.Closed; }
            else throw new InvalidDataException(S.Get("err.notpwy"));
            // What follows is the game's zero padding; anything else is kept as it is.
            int end = r.O;
            bool rest = false;
            for (int i = end; i < payload.Length; i++) if (payload[i] != 0) { rest = true; break; }
            if (rest) { road.PayloadTail = new byte[payload.Length - end]; Array.Copy(payload, end, road.PayloadTail, 0, road.PayloadTail.Length); }
            while (p.Sections.Count < Limits.MinSections) p.Sections.Add(new SectionParam());
            p.Road = road;
            return p;
        }

        // ---- writing ----------------------------------------------------------------------------------------------
        class Wr
        {
            public readonly List<byte> B = new List<byte>();
            public void U32(uint v) { B.Add((byte)(v >> 24)); B.Add((byte)(v >> 16)); B.Add((byte)(v >> 8)); B.Add((byte)v); }
            public void U64(ulong v) { U32((uint)(v >> 32)); U32((uint)v); }
            public void F32(float f) { var t = BitConverter.GetBytes(f); B.Add(t[3]); B.Add(t[2]); B.Add(t[1]); B.Add(t[0]); }
            public void Str(string s)
            {
                var b = Encoding.UTF8.GetBytes(s ?? "");
                U32((uint)b.Length); B.AddRange(b);
                for (int i = 0; i < (4 - b.Length % 4) % 4; i++) B.Add(0);
            }
        }
        static int Pad4(int n) { return n + (4 - n % 4) % 4; }

        public static byte[] BuildPlain(TrackProject p)
        {
            var road = p.Road;
            if (road == null) throw new InvalidOperationException("no road");
            var w = new Wr();
            w.U32(PathwayMagic); w.U32(road.Version); w.U32(road.Flags); w.U64(road.TemplateCode); w.F32(road.Length);
            w.Str(p.Title); w.Str(p.Author);
            w.U32(road.UnknownDc); w.U32(road.DateTime);
            w.F32(road.StartDistance); w.F32(road.GoalDistance);
            w.U32((uint)road.Rows.Length);
            foreach (var row in road.Rows) for (int k = 0; k < 15; k++) w.F32(row[k]);
            w.U32((uint)road.Segments.Count);
            foreach (var s in road.Segments) { w.U32((uint)s.Points); w.U32((uint)s.Start); w.F32(s.Radius); }
            w.U32((uint)road.Vec94.Count);
            foreach (var q in road.Vec94) for (int k = 0; k < 4; k++) w.F32(q[k]);
            w.U32((uint)road.SectionBounds.Count);
            foreach (var f in road.SectionBounds) w.F32(f);
            w.U32((uint)road.Zones.Count);
            foreach (var z in road.Zones) { w.U32(z.Kind & 0xFF); w.F32(z.Start); w.F32(z.End); }
            if (!road.HasParams) w.U32(0);
            else
            {
                w.U32(ParamMagic); w.U32(road.ParamVersion);
                w.U32(p.Circuit ? 0u : 1u); w.U32(p.Seed); w.U32((uint)p.LengthType); w.F32((float)p.Lengthy);
                w.U32(p.UseRandomSeed ? 1u : 0u); w.U32((uint)p.Weather); w.U32(p.StartDateTime);
                w.U32((uint)p.Sections.Count);
                foreach (var s in p.Sections) { w.F32((float)s.Width); w.F32((float)s.Curvy); w.F32((float)s.Sharpness); w.F32((float)s.Bank); }
            }
            if (road.PayloadTail != null) w.B.AddRange(road.PayloadTail);
            // The buffer the game allocates for this (it counts generously; the rest stays zero).
            int t = Encoding.UTF8.GetByteCount(p.Title ?? ""), a = Encoding.UTF8.GetByteCount(p.Author ?? "");
            int gps = road.HasParams ? ((0x28 + 16 * p.Sections.Count) & ~7) : 0;
            int size = 4 * road.SectionBounds.Count + 0xE8 + 12 * road.Segments.Count + Pad4(t) + 4 + gps + Pad4(a)
                     + 60 * road.Rows.Length + 16 * road.Vec94.Count + 20 * road.Zones.Count + 0xC;
            while (w.B.Count < size) w.B.Add(0);
            var payload = w.B.ToArray();
            var f2 = new List<byte>();
            f2.Add(0x0E);
            int body = 2 + 4 + payload.Length + road.FrameTail.Length;
            f2.Add((byte)((body + 4) >> 24)); f2.Add((byte)((body + 4) >> 16)); f2.Add((byte)((body + 4) >> 8)); f2.Add((byte)(body + 4));
            f2.Add(road.FrameTag); f2.Add(road.FrameSub);
            f2.Add((byte)(payload.Length >> 24)); f2.Add((byte)(payload.Length >> 16)); f2.Add((byte)(payload.Length >> 8)); f2.Add((byte)payload.Length);
            f2.AddRange(payload); f2.AddRange(road.FrameTail);
            return f2.ToArray();
        }

        // The pathway alone, as the running game takes and gives it (coursemaker\live): no frame, no cipher.
        public static byte[] Payload(TrackProject p)
        {
            var b = BuildPlain(p); var o = new byte[(int)Be32(b, 7)]; Array.Copy(b, 11, o, 0, o.Length); return o;
        }
        public static TrackProject FromPayload(byte[] payload)
        {
            int n = payload.Length; var b = new byte[n + 12]; b[0] = 0x0E; int a = n + 11; b[1] = (byte)(a >> 24); b[2] = (byte)(a >> 16); b[3] = (byte)(a >> 8); b[4] = (byte)a; b[5] = 0x0A; b[6] = 0x06;
            b[7] = (byte)(n >> 24); b[8] = (byte)(n >> 16); b[9] = (byte)(n >> 8); b[10] = (byte)n; Array.Copy(payload, 0, b, 11, n); return Parse(b);
        }

        // Writes the track with the key of the file it replaces (or of this install's game), through a temporary file.
        public static void Write(string path, TrackProject p, PwyKey key)
        {
            var enc = Crypt(BuildPlain(p), key);
            string tmp = path + ".new";
            File.WriteAllBytes(tmp, enc);
            if (File.Exists(path)) File.Replace(tmp, path, null); else File.Move(tmp, path);
        }

        // The key a file in this game folder uses: the one that opens a track already there, else the region's.
        public static PwyKey KeyFor(GameFolder f, string existing)
        {
            if (existing != null && File.Exists(existing))
            {
                try { PwyKey k; Decrypt(File.ReadAllBytes(existing), out k); if (k != null) return k; } catch { }
            }
            foreach (var t in GameStore.Tracks(f))
            {
                try { PwyKey k; Decrypt(File.ReadAllBytes(t.Pwy), out k); if (k != null) return k; } catch { }
            }
            if (f.TitleId == "BCES00569") return Eu;
            if (f.TitleId == "BCAS20108") return Asia;
            Keys();
            // the EBOOT's key only for its own game: another region's save would get tracks it can't open
            if (ebootKey != null && ebootKey.TitleId != null && f.TitleId != null && ebootKey.TitleId != f.TitleId) return null;
            return ebootKey;
        }

        // For --selftest: an unchanged track written back gives the very same bytes.
        public static string RoundTrip(string path)
        {
            byte[] raw = File.ReadAllBytes(path);
            PwyKey k;
            byte[] plain = Decrypt(raw, out k);
            var p = Parse(plain);
            var back = Crypt(BuildPlain(p), k);
            if (back.Length != raw.Length) return "length differs: " + raw.Length + " -> " + back.Length;
            for (int i = 0; i < raw.Length; i++) if (raw[i] != back[i]) return "first difference at byte " + i;
            return null;
        }
    }
}
