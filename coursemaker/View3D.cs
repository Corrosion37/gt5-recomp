// GT5 Course Maker: draws a World (World.cs) with OpenGL into a buffer and hands the finished picture over as plain dots.
// It runs on a thread of its own, so the window never waits for the graphics card; the picture mode uses the same way, which
// is why it can show the 3D view without a window.
using System;
using System.Collections.Generic;
using System.Threading;

namespace Gt5CourseMaker
{
    class Eye
    {
        public double X, Y, Z, Yaw, Pitch, Fov = 62, Roll;               // Yaw: 0 looks along +x, 90 along +z (degrees)
        public Eye Copy() { return (Eye)MemberwiseClone(); }
        public void Way(out double x, out double y, out double z) { double a = Yaw * Math.PI / 180, b = Pitch * Math.PI / 180; x = Math.Cos(a) * Math.Cos(b); y = Math.Sin(b); z = Math.Sin(a) * Math.Cos(b); }
        public void Look(double x, double y, double z) { double dx = x - X, dy = y - Y, dz = z - Z; Yaw = Math.Atan2(dz, dx) * 180 / Math.PI; Pitch = Math.Atan2(dy, Math.Sqrt(dx * dx + dz * dz)) * 180 / Math.PI; }
    }

    class Frame
    {
        public int W, H; public double Scale = 1; public Eye Eye; public World World; public double Time, Minutes = 14 * 60; public int Weather = 1;   // Scale: dots drawn per dot shown
        public double MarkAt, MarkReach, Mark; public Mesh Extra; public bool Lamps; internal bool Must;
        public Action<byte[], int, int, double> Done;                     // B G R A from the top row down (null: it couldn't be drawn); how long it took, ms. Called on the drawing thread.
    }

    class View3D
    {
        const int ShadowSize = 2048;
        Thread thread; readonly object gate = new object(); Frame next; bool stop; readonly ManualResetEvent ready = new ManualResetEvent(false);
        public string Why; public bool Works;
        static View3D one;
        public static View3D Get() { if (one == null) { one = new View3D(); one.Run(); } return one; }

        void Run() { thread = new Thread(Loop) { IsBackground = true, Name = "3D view" }; thread.Start(); }
        public bool Wait() { ready.WaitOne(20000); return Works; }
        public bool Tried { get { return ready.WaitOne(0); } }
        // The newest wish is drawn; older ones not begun yet are dropped.
        public void Post(Frame f) { lock (gate) { next = f; Monitor.PulseAll(gate); } }
        public byte[] Now(Frame f)                        // draws and waits (picture mode, thumbnails)
        {
            if (!Wait()) return null;
            byte[] o = null; var e = new ManualResetEvent(false); var old = f.Done;
            f.Done = delegate(byte[] d, int w, int h, double ms) { o = d == null ? null : (byte[])d.Clone(); if (old != null) old(d, w, h, ms); e.Set(); };
            f.Must = true; lock (gate) { must.Enqueue(f); Monitor.PulseAll(gate); }
            e.WaitOne(60000); return o;
        }
        readonly Queue<Frame> must = new Queue<Frame>();
        public static void Close() { var v = one; one = null; if (v == null) return; lock (v.gate) { v.stop = true; Monitor.PulseAll(v.gate); } v.thread.Join(2000); }

        void Loop()
        {
            try { string why; if (Gl.Start(out why)) { Setup(); Works = true; } else Why = why; } catch (Exception e) { Why = e.Message; Works = false; }
            ready.Set();
            while (true)
            {
                Frame f;
                lock (gate) { while (next == null && must.Count == 0 && !stop) Monitor.Wait(gate); if (stop) break; if (must.Count > 0) f = must.Dequeue(); else { f = next; next = null; } }
                if (!Works) { f.Done(null, 0, 0, 0); continue; }
                var w = System.Diagnostics.Stopwatch.StartNew();
                try { Draw(f); } catch (Exception e) { Why = e.Message; f.Done(null, 0, 0, 0); continue; }
                f.Done(output, f.W, f.H, w.Elapsed.TotalMilliseconds);
            }
            if (Works) Gl.Stop();
        }

        // ---- what stays on the card ----------------------------------------------------------------------------------------
        int pGround, pSolid, pTree, pCard, pTuft, pSky, pSea, pDark, pDarkTree, pPlain;
        readonly Dictionary<int, Dictionary<string, int>> places = new Dictionary<int, Dictionary<string, int>>();
        int rough, leaves, boards, cards, shadow, shadowFb, emptyVao, samples;
        class Shape3 { public int Vao, Vb, Ib, Count; }
        Shape3 ground, solid, extra, sea; World shown; Theme cardsOf; string boardsOf = null;
        class Kind { public Plant P; public Shape3 Full, Thin; public int NearVb, CardVb, CardVao; public float[] Near = new float[0], Far = new float[0], Dark = new float[0]; public int NNear, NFar, NDark, NDarkNear; public double W; }
        Kind[] kinds = new Kind[0]; int tuftVao, tuftVb;
        int fbMs, rbC, rbD, fbOne, texOne, fbOut, texOut, mw, mh, ow, oh; byte[] output;

        int U(int p, string n) { Dictionary<string, int> d; if (!places.TryGetValue(p, out d)) places[p] = d = new Dictionary<string, int>(); int v; if (!d.TryGetValue(n, out v)) d[n] = v = Gl.GetUniformLocation(p, n); return v; }
        void F(int p, string n, double v) { Gl.Uniform1f(U(p, n), (float)v); }
        void V3(int p, string n, double x, double y, double z) { Gl.Uniform3f(U(p, n), (float)x, (float)y, (float)z); }
        void V3(int p, string n, float[] c) { Gl.Uniform3f(U(p, n), c[0], c[1], c[2]); }

        void Setup()
        {
            pGround = Shaders.Ground(); pSolid = Shaders.Solid(); pTree = Shaders.Tree(); pCard = Shaders.Card(); pTuft = Shaders.Tuft(); pSky = Shaders.Sky(); pSea = Shaders.Sea(); pDark = Shaders.Dark(); pDarkTree = Shaders.DarkTree(); pPlain = Shaders.Plain();
            foreach (int p in new[] { pGround, pSolid, pTree, pCard, pTuft, pSky, pSea, pDark, pDarkTree })
            { Gl.UseProgram(p); Gl.Uniform1i(U(p, "uShadow"), 0); Gl.Uniform1i(U(p, "uRough"), 1); Gl.Uniform1i(U(p, "uLeaf"), 2); Gl.Uniform1i(U(p, "uBoards"), 3); Gl.Uniform1i(U(p, "uCards"), 4); }
            Gl.glPixelStorei(0xCF5, 1); Gl.glPixelStorei(Gl.PACK_ALIGNMENT, 1);
            int an = Math.Min(8, Gl.GetInt(Gl.MAX_TEXTURE_MAX_ANISOTROPY));
            rough = Gl.NewTexture(); Gl.glBindTexture(Gl.TEXTURE_2D, rough); Gl.glTexImage2D(Gl.TEXTURE_2D, 0, Gl.RGBA8, Plants.Noise, Plants.Noise, 0, Gl.RGBA, Gl.UNSIGNED_BYTE, Plants.Rough());
            Gl.GenerateMipmap(Gl.TEXTURE_2D); Filter(Gl.TEXTURE_2D, true, an, true);
            leaves = Gl.NewTexture(); Gl.glBindTexture(Gl.TEXTURE_2D_ARRAY, leaves); Gl.TexImage3D(Gl.TEXTURE_2D_ARRAY, 0, Gl.RGBA8, Plants.Leaf, Plants.Leaf, 4, 0, Gl.RGBA, Gl.UNSIGNED_BYTE, null);
            for (int i = 0; i < 4; i++) Gl.TexSubImage3D(Gl.TEXTURE_2D_ARRAY, 0, 0, 0, i, Plants.Leaf, Plants.Leaf, 1, Gl.RGBA, Gl.UNSIGNED_BYTE, Plants.Leaves(i));
            Gl.GenerateMipmap(Gl.TEXTURE_2D_ARRAY); Filter(Gl.TEXTURE_2D_ARRAY, true, an, false);
            shadow = Gl.NewTexture(); Gl.glBindTexture(Gl.TEXTURE_2D_ARRAY, shadow); Gl.TexImage3D(Gl.TEXTURE_2D_ARRAY, 0, Gl.DEPTH_COMPONENT32F, ShadowSize, ShadowSize, 3, 0, Gl.DEPTH_COMPONENT, Gl.FLOAT, null);
            Filter(Gl.TEXTURE_2D_ARRAY, false, 1, false); Gl.glTexParameteri(Gl.TEXTURE_2D_ARRAY, Gl.TEXTURE_COMPARE_MODE, Gl.COMPARE_REF_TO_TEXTURE); Gl.glTexParameteri(Gl.TEXTURE_2D_ARRAY, Gl.TEXTURE_COMPARE_FUNC, Gl.LEQUAL);
            shadowFb = Gl.One(Gl.GenFramebuffers); emptyVao = Gl.One(Gl.GenVertexArrays);
            samples = Math.Min(4, Gl.GetInt(Gl.MAX_SAMPLES));
        }
        static void Filter(int t, bool mip, int aniso, bool repeat)
        {
            Gl.glTexParameteri(t, Gl.TEXTURE_MIN_FILTER, mip ? Gl.LINEAR_MIPMAP_LINEAR : Gl.LINEAR); Gl.glTexParameteri(t, Gl.TEXTURE_MAG_FILTER, Gl.LINEAR);
            Gl.glTexParameteri(t, Gl.TEXTURE_WRAP_S, repeat ? Gl.REPEAT : Gl.CLAMP_TO_EDGE); Gl.glTexParameteri(t, Gl.TEXTURE_WRAP_T, repeat ? Gl.REPEAT : Gl.CLAMP_TO_EDGE);
            if (aniso > 1) Gl.glTexParameteri(t, Gl.TEXTURE_MAX_ANISOTROPY, aniso);
        }

        Shape3 Upload(Shape3 s, Mesh m, int usage)
        {
            if (s == null) { s = new Shape3 { Vao = Gl.One(Gl.GenVertexArrays), Vb = Gl.One(Gl.GenBuffers), Ib = Gl.One(Gl.GenBuffers) }; }
            Gl.BindVertexArray(s.Vao); Gl.BindBuffer(Gl.ARRAY_BUFFER, s.Vb); Gl.BufferF(Gl.ARRAY_BUFFER, (IntPtr)(m.V.Count * 4), m.V.ToArray(), usage);
            Gl.BindBuffer(Gl.ELEMENT_ARRAY_BUFFER, s.Ib); Gl.BufferI(Gl.ELEMENT_ARRAY_BUFFER, (IntPtr)(m.I.Count * 4), m.I.ToArray(), usage);
            int st = m.Stride * 4; At(0, 3, st, 0); At(1, 3, st, 12); At(2, 4, st, 24); if (m.Stride > 10) At(3, 4, st, 40);
            Gl.BindVertexArray(0); s.Count = m.I.Count; return s;
        }
        static void At(int i, int n, int stride, int off) { Gl.EnableVertexAttribArray(i); Gl.VertexAttribPointer(i, n, Gl.FLOAT, false, stride, (IntPtr)off); }
        void Instances(int vao, int vb) { Gl.BindVertexArray(vao); Gl.BindBuffer(Gl.ARRAY_BUFFER, vb); At(3, 4, 32, 0); At(4, 4, 32, 16); Gl.VertexAttribDivisor(3, 1); Gl.VertexAttribDivisor(4, 1); Gl.BindVertexArray(0); }

        void Show(World w)
        {
            if (w == shown) return;
            ground = Upload(ground, w.Ground, Gl.STATIC_DRAW); solid = Upload(solid, w.Solid, Gl.STATIC_DRAW);
            if (w.T.Sea) { var m = new Mesh(); double h = 9000, y = w.SeaLevel; m.Add(w.Middle[0] - h, y, w.Middle[2] - h, 0, 1, 0, 0, 0, 0, 0); m.Add(w.Middle[0] - h, y, w.Middle[2] + h, 0, 1, 0, 0, 0, 0, 0); m.Add(w.Middle[0] + h, y, w.Middle[2] + h, 0, 1, 0, 0, 0, 0, 0); m.Add(w.Middle[0] + h, y, w.Middle[2] - h, 0, 1, 0, 0, 0, 0, 0); m.Quad(0, 1, 2, 3); sea = Upload(sea, m, Gl.STATIC_DRAW); }
            if (cardsOf != w.T) { MakeKinds(w.T); cardsOf = w.T; }
            if (boardsOf != w.Banner)
            {
                if (boards == 0) { boards = Gl.NewTexture(); Gl.glBindTexture(Gl.TEXTURE_2D_ARRAY, boards); Gl.TexImage3D(Gl.TEXTURE_2D_ARRAY, 0, Gl.RGBA8, Plants.BoardW, Plants.BoardH, Plants.Boards, 0, Gl.RGBA, Gl.UNSIGNED_BYTE, null); }
                Gl.glBindTexture(Gl.TEXTURE_2D_ARRAY, boards);
                for (int i = 0; i < Plants.Boards; i++) if (boardsOf == null || i == 0) Gl.TexSubImage3D(Gl.TEXTURE_2D_ARRAY, 0, 0, 0, i, Plants.BoardW, Plants.BoardH, 1, Gl.RGBA, Gl.UNSIGNED_BYTE, Plants.Board(i, w.Banner));
                Gl.GenerateMipmap(Gl.TEXTURE_2D_ARRAY); Filter(Gl.TEXTURE_2D_ARRAY, true, 8, false); boardsOf = w.Banner;
            }
            if (tuftVao == 0) { tuftVao = Gl.One(Gl.GenVertexArrays); tuftVb = Gl.One(Gl.GenBuffers); Instances(tuftVao, tuftVb); }
            Gl.BindBuffer(Gl.ARRAY_BUFFER, tuftVb); Gl.BufferF(Gl.ARRAY_BUFFER, (IntPtr)(w.Tufts.Length * 4), w.Tufts, Gl.STATIC_DRAW);
            shown = w;
        }

        // The theme's trees, and a picture of each for those far away.
        void MakeKinds(Theme t)
        {
            const int CW = 256, CH = 512;
            kinds = new Kind[t.Trees.Length];
            for (int i = 0; i < kinds.Length; i++)
            {
                var p = t.Trees[i]; var k = new Kind { P = p, W = Math.Max(p.Width * 1.3, p.Height * 0.3) };
                k.Full = Upload(null, Plants.Make(p, 100u + (uint)i), Gl.STATIC_DRAW);
                var thin = new Plant(p.Name, p.Height, p.Trunk, p.Width, p.Shape, p.Leaf, Math.Max(14, p.Cards / 4), p.CardSize * 1.75, 0, 0) { Dark = p.Dark, Light = p.Light };
                k.Thin = Upload(null, Plants.Make(thin, 100u + (uint)i), Gl.STATIC_DRAW);
                k.NearVb = Gl.One(Gl.GenBuffers); k.CardVb = Gl.One(Gl.GenBuffers); k.CardVao = Gl.One(Gl.GenVertexArrays);
                Instances(k.Full.Vao, k.NearVb); Instances(k.Thin.Vao, k.NearVb); Instances(k.CardVao, k.CardVb); kinds[i] = k;
            }
            if (cards != 0) Gl.glDeleteTextures(1, new[] { cards });
            cards = Gl.NewTexture(); Gl.glBindTexture(Gl.TEXTURE_2D_ARRAY, cards); Gl.TexImage3D(Gl.TEXTURE_2D_ARRAY, 0, Gl.RGBA8, CW, CH, kinds.Length, 0, Gl.RGBA, Gl.UNSIGNED_BYTE, null);
            int fb = Gl.One(Gl.GenFramebuffers), rb = Gl.One(Gl.GenRenderbuffers); Gl.BindRenderbuffer(Gl.RENDERBUFFER, rb); Gl.RenderbufferStorage(Gl.RENDERBUFFER, Gl.DEPTH_COMPONENT24, CW, CH);
            Gl.BindFramebuffer(Gl.FRAMEBUFFER, fb); Gl.glViewport(0, 0, CW, CH); Gl.glEnable(Gl.DEPTH_TEST); Gl.glDepthMask(true); Gl.glDisable(Gl.CULL_FACE); Gl.glDisable(Gl.BLEND);
            Gl.UseProgram(pTree); Bind(1, Gl.TEXTURE_2D, rough); Bind(2, Gl.TEXTURE_2D_ARRAY, leaves);
            for (int i = 0; i < kinds.Length; i++)
            {
                var k = kinds[i]; double h = k.P.Height * 1.04, w = k.W;
                Gl.FramebufferTextureLayer(Gl.FRAMEBUFFER, Gl.COLOR_ATTACHMENT0, cards, 0, i); Gl.FramebufferRenderbuffer(Gl.FRAMEBUFFER, Gl.DEPTH_ATTACHMENT, Gl.RENDERBUFFER, rb);
                Gl.glClearColor(0, 0, 0, 0); Gl.glClear(Gl.COLOR_BUFFER_BIT | Gl.DEPTH_BUFFER_BIT);
                var vp = new[] { (float)(2 / w), 0, 0, 0, 0, (float)(2 / h), 0, 0, 0, 0, -0.02f, 0, 0, -1, 0, 1 };
                Gl.UniformMatrix4fv(U(pTree, "uVP"), 1, false, vp); F(pTree, "uH", k.P.Height); F(pTree, "uFlat", 1); F(pTree, "uSway", 0); F(pTree, "uSnowy", t.Snow > 0 ? 1 : 0); V3(pTree, "uEye", 0, k.P.Height / 2, 60); V3(pTree, "cDark", k.P.Dark); V3(pTree, "cLight", k.P.Light);
                Gl.BindBuffer(Gl.ARRAY_BUFFER, k.NearVb); Gl.BufferF(Gl.ARRAY_BUFFER, (IntPtr)32, new[] { 0, 0, 0, (float)k.P.Height, 0.6f, 0.5f, 0, 0 }, Gl.STREAM_DRAW);
                Gl.BindVertexArray(k.Full.Vao); Gl.DrawElementsInstanced(Gl.TRIANGLES, k.Full.Count, Gl.UNSIGNED_INT, IntPtr.Zero, 1);
            }
            Gl.BindVertexArray(0); Gl.BindFramebuffer(Gl.FRAMEBUFFER, 0); Gl.DeleteFramebuffers(1, new[] { fb }); Gl.DeleteRenderbuffers(1, new[] { rb });
            Gl.glBindTexture(Gl.TEXTURE_2D_ARRAY, cards); Gl.GenerateMipmap(Gl.TEXTURE_2D_ARRAY); Filter(Gl.TEXTURE_2D_ARRAY, true, 4, false);
        }
        static void Bind(int unit, int target, int tex) { Gl.ActiveTexture(Gl.TEXTURE0 + unit); Gl.glBindTexture(target, tex); Gl.ActiveTexture(Gl.TEXTURE0); }

        void Size(int w, int h, double scale)
        {
            int rw = Math.Max(16, (int)(w * scale)), rh = Math.Max(16, (int)(h * scale));
            if (rw != mw || rh != mh)
            {
                if (fbMs == 0) { fbMs = Gl.One(Gl.GenFramebuffers); rbC = Gl.One(Gl.GenRenderbuffers); rbD = Gl.One(Gl.GenRenderbuffers); fbOne = Gl.One(Gl.GenFramebuffers); texOne = Gl.NewTexture(); }
                Gl.BindRenderbuffer(Gl.RENDERBUFFER, rbC); Gl.RenderbufferStorageMultisample(Gl.RENDERBUFFER, samples, Gl.RGBA8, rw, rh); Gl.BindRenderbuffer(Gl.RENDERBUFFER, rbD); Gl.RenderbufferStorageMultisample(Gl.RENDERBUFFER, samples, Gl.DEPTH_COMPONENT32F, rw, rh);
                Gl.BindFramebuffer(Gl.FRAMEBUFFER, fbMs); Gl.FramebufferRenderbuffer(Gl.FRAMEBUFFER, Gl.COLOR_ATTACHMENT0, Gl.RENDERBUFFER, rbC); Gl.FramebufferRenderbuffer(Gl.FRAMEBUFFER, Gl.DEPTH_ATTACHMENT, Gl.RENDERBUFFER, rbD);
                if (Gl.CheckFramebufferStatus(Gl.FRAMEBUFFER) != Gl.FRAMEBUFFER_COMPLETE) throw new InvalidOperationException("no buffer to draw in");
                Target(fbOne, texOne, rw, rh); mw = rw; mh = rh;
            }
            if (w != ow || h != oh)
            {
                if (fbOut == 0) { fbOut = Gl.One(Gl.GenFramebuffers); texOut = Gl.NewTexture(); }
                Target(fbOut, texOut, w, h); ow = w; oh = h; output = new byte[w * h * 4];
            }
        }
        static void Target(int fb, int tex, int w, int h)
        {
            Gl.glBindTexture(Gl.TEXTURE_2D, tex); Gl.glTexImage2D(Gl.TEXTURE_2D, 0, Gl.RGBA8, w, h, 0, Gl.RGBA, Gl.UNSIGNED_BYTE, null); Filter(Gl.TEXTURE_2D, false, 1, false);
            Gl.BindFramebuffer(Gl.FRAMEBUFFER, fb); Gl.FramebufferTexture2D(Gl.FRAMEBUFFER, Gl.COLOR_ATTACHMENT0, Gl.TEXTURE_2D, tex, 0);
        }

        // ---- light for the hour and the weather --------------------------------------------------------------------------------
        class Air { public double[] Sun, SunCol, Zenith, Haze, Bounce; public double Fog, Exposure, Cloud, Wet, Night, Lift, Grey; }
        static double[] Mix(double[] a, double[] b, double f) { f = Math.Max(0, Math.Min(1, f)); return new[] { a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f, a[2] + (b[2] - a[2]) * f }; }
        static double[] Times(double[] a, double f) { return new[] { a[0] * f, a[1] * f, a[2] * f }; }
        static double Lum(double[] c) { return c[0] * 0.3 + c[1] * 0.59 + c[2] * 0.11; }
        static double Soft(double a, double b, double v) { v = Math.Max(0, Math.Min(1, (v - a) / (b - a))); return v * v * (3 - 2 * v); }

        // Where the sun stands at an hour, as the game works it out (x east, z south), and how bright its picture is then; 1: full day.
        static readonly double[] Heights = { -0.30, -0.12, 0, 0.063, 0.19, 0.35, 0.50 }, Brights = { 0.03, 0.06, 0.17, 0.22, 0.33, 0.62, 1 };
        static readonly double[] Dusks = { 0, 1, 2, 2.5, 3 }, Dusky = { 1, 0.46, 0.22, 0.12, 0.05 };
        static double Along(double[] at, double[] v, double x) { for (int i = 1; i < at.Length; i++) if (x < at[i]) return v[i - 1] + (v[i] - v[i - 1]) * Math.Max(0, (x - at[i - 1]) / (at[i] - at[i - 1])); return v[v.Length - 1]; }
        public static double SunAt(Theme t, double hour, out double x, out double y, out double z)
        {
            if (t.Hours == 0) { x = 0.51; y = 0.74; z = 0.43; return 1; }
            if (t.Dusk)
            {
                double on = hour - t.First, high = (40 - 19 * on) * Math.PI / 180, round = (230 + 14 * on) * Math.PI / 180;
                x = Math.Sin(round) * Math.Cos(high); y = Math.Sin(high); z = -Math.Cos(round) * Math.Cos(high); return Along(Dusks, Dusky, on);
            }
            double w = (t.Day + 0.5) * 0.0172142, d = 0.33281 - 22.984 * Math.Cos(w) - 0.3499 * Math.Cos(2 * w) - 0.1398 * Math.Cos(3 * w) + 3.7872 * Math.Sin(w) + 0.0325 * Math.Sin(2 * w) + 0.07187 * Math.Sin(3 * w);
            double late = 0.0072 * Math.Cos(w) - 0.0528 * Math.Cos(2 * w) - 0.0012 * Math.Cos(3 * w) - 0.1229 * Math.Sin(w) - 0.1565 * Math.Sin(2 * w) - 0.0041 * Math.Sin(3 * w);
            double ha = ((hour + late) * 15 - 180) * Math.PI / 180, phi = t.North * Math.PI / 180; d *= Math.PI / 180;
            y = Math.Sin(phi) * Math.Sin(d) + Math.Cos(phi) * Math.Cos(d) * Math.Cos(ha); x = -Math.Cos(d) * Math.Sin(ha); z = (Math.Sin(phi) * y - Math.Sin(d)) / Math.Cos(phi); return Along(Heights, Brights, y);
        }

        static Air Weather(Theme t, double minutes, int weather)
        {
            var a = new Air(); // the game's numbers: 0 left open, 1 sunny, 2 wet, 3 snow
            double[] clouds = { 0.10, 0.10, 1.0, 0.9 }; a.Cloud = clouds[Math.Max(0, Math.Min(3, weather))]; a.Wet = weather == 2 && t.Surface == 0 ? 1 : 0;
            double sx, sy, sz, bright = SunAt(t, minutes / 60, out sx, out sy, out sz);
            double up = sy, day = Soft(-0.10, 0.16, sy), high = Soft(0.0, 0.42, sy); a.Night = 1 - Soft(-0.16, 0.02, sy);
            double[] sun = Mix(new[] { 2.3, 0.86, 0.30 }, new[] { 3.5, 3.22, 2.78 }, high); sun = Times(sun, Soft(-0.03, 0.07, sy));
            double[] zen = Mix(Mix(new[] { 0.0035, 0.006, 0.016 }, new[] { 0.070, 0.135, 0.20 }, day), new[] { 0.085, 0.29, 0.80 }, high), hz = Mix(Mix(new[] { 0.010, 0.014, 0.028 }, new[] { 0.35, 0.41, 0.43 }, day), new[] { t.Haze[0] * 1.35, t.Haze[1] * 1.38, t.Haze[2] * 1.42 }, high);
            double[] midday = { t.Haze[0] * 1.35, t.Haze[1] * 1.38, t.Haze[2] * 1.42 }; double dim = 0.56 * bright * (Lum(new[] { 0.085, 0.29, 0.80 }) + Lum(midday)) / (Lum(zen) + Lum(hz));   // the sky as bright as in the game
            zen = Mix(zen, hz, t.Pale * high);
            if (a.Night > 0.5) { double az = 2.2; sun = new[] { 0.055, 0.075, 0.12 }; sx = Math.Cos(az) * 0.7; sz = Math.Sin(az) * 0.7; sy = 0.714; }
            double c = a.Cloud, grey = c * c, sum = (zen[0] + zen[1] + zen[2]) / 3 + (hz[0] + hz[1] + hz[2]) / 3;
            sun = Times(sun, 1 - 0.95 * grey); zen = Mix(zen, new[] { sum * 0.44, sum * 0.47, sum * 0.52 }, grey * 0.94); hz = Mix(hz, new[] { sum * 0.50, sum * 0.53, sum * 0.57 }, grey * 0.94);
            a.Sun = new[] { sx, sy, sz }; a.SunCol = sun; a.Zenith = zen; a.Haze = hz; var g = Mix(new double[] { t.Grass[0], t.Grass[1], t.Grass[2] }, new[] { 0.3, 0.3, 0.3 }, 0.35);
            double lum = (sun[0] + sun[1] + sun[2]) / 3 * Math.Max(0.05, sy) + (zen[0] + zen[1] + zen[2]) / 3; a.Bounce = new[] { g[0] * lum * 0.52, g[1] * lum * 0.52, g[2] * lum * 0.52 };
            a.Fog = weather == 2 ? 1 / 1900.0 : weather == 3 ? 1 / 1300.0 : 1 / 6200.0; a.Exposure = dim * (1 + 0.5 * grey * day);
            // In the shade the land keeps more of its brightness than the game leaves it, so road, kerbs and trees can be read at every hour.
            double shade = (Lum(zen) * 0.62 + Lum(hz) * 0.42) * a.Exposure, noon = (Lum(new[] { 0.15, 0.38, 0.86 }) * 0.62 + Lum(midday) * 0.42) * 0.56;
            a.Lift = Math.Max(1, noon * (0.08 + 0.92 * bright) / Math.Max(1e-5, shade)); a.Grey = 0.55 * (1 - Soft(0.02, 0.34, up)); return a;
        }

        // ---- a picture --------------------------------------------------------------------------------------------------------------
        static float[] Mul(float[] a, float[] b)
        {
            var o = new float[16];
            for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) o[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
            return o;
        }
        static float[] LookAlong(double ex, double ey, double ez, double fx, double fy, double fz, double ux, double uy, double uz)
        {
            double sx = fy * uz - fz * uy, sy = fz * ux - fx * uz, sz = fx * uy - fy * ux, l = Math.Sqrt(sx * sx + sy * sy + sz * sz); sx /= l; sy /= l; sz /= l;
            double vx = sy * fz - sz * fy, vy = sz * fx - sx * fz, vz = sx * fy - sy * fx;
            return new[] { (float)sx, (float)vx, (float)-fx, 0, (float)sy, (float)vy, (float)-fy, 0, (float)sz, (float)vz, (float)-fz, 0, (float)-(sx * ex + sy * ey + sz * ez), (float)-(vx * ex + vy * ey + vz * ez), (float)(fx * ex + fy * ey + fz * ez), 1 };
        }
        // Where a place appears in a picture of that size; false: behind the eye.
        public static bool Place(Eye e, int w, int h, double x, double y, double z, out double px, out double py)
        {
            double fx, fy, fz; e.Way(out fx, out fy, out fz); double sx = -fz, sz = fx, l = Math.Sqrt(sx * sx + sz * sz); sx /= l; sz /= l; double vx = -sz * fy, vy = sz * fx - sx * fz, vz = sx * fy;
            double dx = x - e.X, dy = y - e.Y, dz = z - e.Z, d = dx * fx + dy * fy + dz * fz, t = Math.Tan(e.Fov * Math.PI / 360) * 1.0; px = py = 0; if (d < 0.1) return false;
            px = w / 2.0 + (dx * sx + dz * sz) / d / t * h / 2; py = h / 2.0 - (dx * vx + dy * vy + dz * vz) / d / t * h / 2; return true;
        }
        // The way from the eye through a dot of the picture.
        public static void Ray(Eye e, int w, int h, double px, double py, out double x, out double y, out double z)
        {
            double fx, fy, fz; e.Way(out fx, out fy, out fz); double sx = -fz, sz = fx, l = Math.Sqrt(sx * sx + sz * sz); sx /= l; sz /= l; double vx = -sz * fy, vy = sz * fx - sx * fz, vz = sx * fy;
            double t = Math.Tan(e.Fov * Math.PI / 360), a = (px - w / 2.0) / (h / 2.0) * t, b = (h / 2.0 - py) / (h / 2.0) * t;
            x = fx + sx * a + vx * b; y = fy + vy * b; z = fz + sz * a + vz * b; l = Math.Sqrt(x * x + y * y + z * z); x /= l; y /= l; z /= l;
        }

        void Draw(Frame f)
        {
            var w = f.World; Show(w); Size(f.W, f.H, f.Scale); var e = f.Eye; var air = Weather(w.T, f.Minutes, f.Weather);
            double fx, fy, fz; e.Way(out fx, out fy, out fz); double high = Math.Max(0, e.Y - w.Height(e.X, e.Z)), zoom = Math.Max(1, high / 90);
            double rollX = 0, rollY = 1, rollZ = 0; if (e.Roll != 0) { double r = e.Roll * Math.PI / 180, l = Math.Sqrt(fx * fx + fz * fz); rollX = -fz / l * Math.Sin(r); rollZ = fx / l * Math.Sin(r); rollY = Math.Cos(r); }
            var view = LookAlong(e.X, e.Y, e.Z, fx, fy, fz, rollX, rollY, rollZ);
            double near = Math.Max(0.12, Math.Min(6, high * 0.03)), far = 16000, t = 1 / Math.Tan(e.Fov * Math.PI / 360), asp = (double)f.W / f.H;
            var proj = new[] { (float)(t / asp), 0, 0, 0, 0, (float)t, 0, 0, 0, 0, (float)((far + near) / (near - far)), -1, 0, 0, (float)(2 * far * near / (near - far)), 0 }; var vp = Mul(proj, view);

            // which trees are in the picture, and how
            double[] reach = { 38 * zoom, 160 * zoom, 760 * zoom }; double full = f.Scale >= 1 ? 120 : 75;
            Sort(w, e, fx, fy, fz, Math.Atan(Math.Tan(e.Fov * Math.PI / 360) * Math.Sqrt(1 + asp * asp)) + 0.05, high > 160 ? 0 : full, Math.Min(900, reach[2]));

            // shadows
            var sh = new float[3][]; Gl.glEnable(Gl.DEPTH_TEST); Gl.glDepthFunc(Gl.LESS); Gl.glDepthMask(true); Gl.glDisable(Gl.BLEND); Gl.glDisable(Gl.CULL_FACE);
            Gl.BindFramebuffer(Gl.FRAMEBUFFER, shadowFb); Gl.glDrawBuffer(Gl.NONE); Gl.glReadBuffer(Gl.NONE); Gl.glViewport(0, 0, ShadowSize, ShadowSize); Gl.glEnable(Gl.DEPTH_CLAMP); Bind(2, Gl.TEXTURE_2D_ARRAY, leaves);
            if (f.Extra != null) extra = Upload(extra, f.Extra, Gl.STREAM_DRAW);
            bool cast = air.SunCol[1] > 0.08;
            for (int k = 0; k < 3; k++)
            {
                double r = reach[k] * 0.74, cx = e.X + fx * reach[k] * 0.52, cy = e.Y + fy * reach[k] * 0.52, cz = e.Z + fz * reach[k] * 0.52, deep = r + 70;
                double[] s = air.Sun; double upx = Math.Abs(s[1]) > 0.95 ? 1 : 0, upy = Math.Abs(s[1]) > 0.95 ? 0 : 1;
                var lv = LookAlong(0, 0, 0, -s[0], -s[1], -s[2], upx, upy, 0);
                double lx = lv[0] * cx + lv[4] * cy + lv[8] * cz, ly = lv[1] * cx + lv[5] * cy + lv[9] * cz, lz = lv[2] * cx + lv[6] * cy + lv[10] * cz, tx = 2 * r / ShadowSize; lx = Math.Floor(lx / tx) * tx; ly = Math.Floor(ly / tx) * tx;
                lv[12] = (float)-lx; lv[13] = (float)-ly; lv[14] = (float)-lz;
                sh[k] = Mul(new[] { (float)(1 / r), 0, 0, 0, 0, (float)(1 / r), 0, 0, 0, 0, (float)(-1 / deep), 0, 0, 0, 0, 1 }, lv);
                Gl.FramebufferTextureLayer(Gl.FRAMEBUFFER, Gl.DEPTH_ATTACHMENT, shadow, 0, k); Gl.glClear(Gl.DEPTH_BUFFER_BIT); if (!cast) continue;
                Gl.glEnable(Gl.POLYGON_OFFSET_FILL); Gl.glPolygonOffset(1.6f, 3f);
                Gl.UseProgram(pDark); Gl.UniformMatrix4fv(U(pDark, "uVP"), 1, false, sh[k]); Mesh3(solid); if (f.Extra != null) Mesh3(extra); if (k > 0) Mesh3(ground);
                Gl.UseProgram(pDarkTree); Gl.UniformMatrix4fv(U(pDarkTree, "uVP"), 1, false, sh[k]);
                foreach (var q in kinds) { if (q.NDark == 0) continue; F(pDarkTree, "uH", q.P.Height); Gl.BindBuffer(Gl.ARRAY_BUFFER, q.NearVb); if (k == 0) Gl.BufferF(Gl.ARRAY_BUFFER, (IntPtr)(q.NDark * 32), q.Dark, Gl.STREAM_DRAW); var m = k == 0 ? q.Full : q.Thin; Gl.BindVertexArray(m.Vao); Gl.DrawElementsInstanced(Gl.TRIANGLES, m.Count, Gl.UNSIGNED_INT, IntPtr.Zero, k == 0 ? q.NDarkNear : q.NDark); }
                Gl.glDisable(Gl.POLYGON_OFFSET_FILL);
            }
            Gl.glDisable(Gl.DEPTH_CLAMP);

            // the picture
            Gl.BindFramebuffer(Gl.FRAMEBUFFER, fbMs); Gl.glViewport(0, 0, mw, mh); Gl.glClearColor(0, 0, 0, 1); Gl.glClear(Gl.COLOR_BUFFER_BIT | Gl.DEPTH_BUFFER_BIT); Gl.glEnable(Gl.MULTISAMPLE);
            Bind(0, Gl.TEXTURE_2D_ARRAY, shadow); Bind(1, Gl.TEXTURE_2D, rough); Bind(3, Gl.TEXTURE_2D_ARRAY, boards); Bind(4, Gl.TEXTURE_2D_ARRAY, cards);
            foreach (int p in new[] { pGround, pSolid, pTree, pCard, pTuft, pSky, pSea })
            {
                Gl.UseProgram(p); Gl.UniformMatrix4fv(U(p, "uVP"), 1, false, vp); for (int k = 0; k < 3; k++) Gl.UniformMatrix4fv(U(p, "uSh[" + k + "]"), 1, false, sh[k]);
                V3(p, "uEye", e.X, e.Y, e.Z); V3(p, "uSun", air.Sun[0], air.Sun[1], air.Sun[2]); V3(p, "uSunCol", air.SunCol[0], air.SunCol[1], air.SunCol[2]); V3(p, "uZenith", air.Zenith[0], air.Zenith[1], air.Zenith[2]); V3(p, "uHaze", air.Haze[0], air.Haze[1], air.Haze[2]); V3(p, "uBounce", air.Bounce[0], air.Bounce[1], air.Bounce[2]);
                F(p, "uFog", air.Fog * (w.T.Snow > 0 ? 0.55 : 1) / Math.Max(1, zoom * 0.35)); F(p, "uExposure", air.Exposure); F(p, "uCloud", air.Cloud); F(p, "uWet", air.Wet); F(p, "uNight", air.Night); F(p, "uLift", air.Lift); F(p, "uGrey", air.Grey); F(p, "uTime", f.Time); V3(p, "uReach", reach[0], reach[1], reach[2]);
                F(p, "uLamp", f.Lamps && air.Night > 0.05 ? air.Night : 0); V3(p, "uLampAt", e.X, e.Y - 0.4, e.Z); V3(p, "uLampDir", fx, fy - 0.03, fz);
            }
            var T = w.T; Gl.glEnable(Gl.CULL_FACE); Gl.glCullFace(Gl.BACK);
            Gl.UseProgram(pGround); V3(pGround, "cGrass", T.Grass); V3(pGround, "cGrass2", T.Grass2); V3(pGround, "cField", T.Field); V3(pGround, "cDirt", T.Dirt); V3(pGround, "cRock", T.Rock); V3(pGround, "cRoad", T.Road); { var a = T.Trees[0]; double q = T.Snow > 0 ? 0.55 : 0.62; V3(pGround, "cWood", (a.Dark[0] + a.Light[0]) * q, (a.Dark[1] + a.Light[1]) * q, (a.Dark[2] + a.Light[2]) * q); } F(pGround, "uFields", T.Fields); F(pGround, "uSnow", T.Snow); Gl.Uniform1i(U(pGround, "uSurface"), T.Surface); F(pGround, "uLine", w.Line); F(pGround, "uGoal", w.Goal); F(pGround, "uBlue", T.Code == "toscana" ? 1 : 0); F(pGround, "uInset", T.Inset); F(pGround, "uYellow", T.Yellow ? 1 : 0); F(pGround, "uClosed", w.R.Closed ? w.Length : 0);
            Gl.Uniform4f(U(pGround, "uMark"), (float)f.MarkAt, (float)Math.Max(0.1, f.MarkReach), 0, (float)f.Mark); Mesh3(ground);
            Gl.glDisable(Gl.CULL_FACE); Gl.UseProgram(pSolid); Mesh3(solid); if (f.Extra != null) Mesh3(extra);
            if (T.Sea) { Gl.UseProgram(pSea); Mesh3(sea); }
            Gl.glEnable(Gl.SAMPLE_ALPHA_TO_COVERAGE);
            Gl.UseProgram(pTree); F(pTree, "uFlat", 0); F(pTree, "uSway", 1); F(pTree, "uSnowy", T.Snow > 0 ? 1 : 0);
            foreach (var q in kinds)
            {
                if (q.NNear == 0) continue; F(pTree, "uH", q.P.Height); V3(pTree, "cDark", q.P.Dark); V3(pTree, "cLight", q.P.Light); Gl.BindBuffer(Gl.ARRAY_BUFFER, q.NearVb); Gl.BufferF(Gl.ARRAY_BUFFER, (IntPtr)(q.NNear * 32), q.Near, Gl.STREAM_DRAW);
                Gl.BindVertexArray(q.Full.Vao); Gl.DrawElementsInstanced(Gl.TRIANGLES, q.Full.Count, Gl.UNSIGNED_INT, IntPtr.Zero, q.NNear);
            }
            Gl.UseProgram(pCard); double hl = Math.Sqrt(fx * fx + fz * fz); V3(pCard, "uSide", -fz / hl, 0, fx / hl); double vux = -fx / hl * fy, vuy = hl, vuz = -fz / hl * fy; V3(pCard, "uUp", vux, vuy, vuz);
            for (int i = 0; i < kinds.Length; i++)
            {
                var q = kinds[i]; if (q.NFar == 0) continue; F(pCard, "uH", q.P.Height); F(pCard, "uW", q.W); F(pCard, "uLayer", i); Gl.BindBuffer(Gl.ARRAY_BUFFER, q.CardVb); Gl.BufferF(Gl.ARRAY_BUFFER, (IntPtr)(q.NFar * 32), q.Far, Gl.STREAM_DRAW);
                Gl.BindVertexArray(q.CardVao); Gl.DrawArraysInstanced(Gl.TRIANGLES, 0, 6, q.NFar);
            }
            if (high < 60 && w.TuftFrom.Count > 1)
            {
                double fade = f.Scale >= 1 ? 85 : 55; Gl.UseProgram(pTuft); F(pTuft, "uFar", fade); V3(pTuft, "cGrass", T.Grass); V3(pTuft, "cGrass2", T.Grass2); V3(pTuft, "cDry", T.Field); Gl.BindVertexArray(tuftVao); Gl.BindBuffer(Gl.ARRAY_BUFFER, tuftVb);
                for (int i = 0; i + 1 < w.TuftFrom.Count; i++)
                {
                    var m = w.TuftAt[i]; double dx = m[0] - e.X, dy = m[1] - e.Y, dz = m[2] - e.Z, d = Math.Sqrt(dx * dx + dy * dy + dz * dz); int n = w.TuftFrom[i + 1] - w.TuftFrom[i];
                    if (n == 0 || d > fade + 30 || (d > 40 && dx * fx + dy * fy + dz * fz < 0)) continue;
                    At(3, 4, 32, w.TuftFrom[i] * 32); At(4, 4, 32, w.TuftFrom[i] * 32 + 16); Gl.DrawArraysInstanced(Gl.TRIANGLES, 0, 12, n);
                }
            }
            Gl.glDisable(Gl.SAMPLE_ALPHA_TO_COVERAGE); Gl.glDepthFunc(Gl.LEQUAL); Gl.UseProgram(pSky); Gl.UniformMatrix4fv(U(pSky, "uInv"), 1, false, Invert(vp)); Gl.BindVertexArray(emptyVao); Gl.glDrawArrays(Gl.TRIANGLES, 0, 3); Gl.BindVertexArray(0);

            // smooth the edges, bring it to its size, turn it the right way up, fetch it
            Gl.BindFramebuffer(Gl.READ_FRAMEBUFFER, fbMs); Gl.BindFramebuffer(Gl.DRAW_FRAMEBUFFER, fbOne); Gl.BlitFramebuffer(0, 0, mw, mh, 0, 0, mw, mh, Gl.COLOR_BUFFER_BIT, Gl.NEAREST);
            Gl.BindFramebuffer(Gl.READ_FRAMEBUFFER, fbOne); Gl.BindFramebuffer(Gl.DRAW_FRAMEBUFFER, fbOut); Gl.BlitFramebuffer(0, 0, mw, mh, 0, oh, ow, 0, Gl.COLOR_BUFFER_BIT, Gl.LINEAR);
            Gl.BindFramebuffer(Gl.FRAMEBUFFER, fbOut); Gl.glReadPixels(0, 0, ow, oh, Gl.BGRA, Gl.UNSIGNED_BYTE, output); Gl.BindFramebuffer(Gl.FRAMEBUFFER, 0);
        }
        static void Mesh3(Shape3 s) { Gl.BindVertexArray(s.Vao); Gl.glDrawElements(Gl.TRIANGLES, s.Count, Gl.UNSIGNED_INT, IntPtr.Zero); }

        void Sort(World w, Eye e, double fx, double fy, double fz, double half, double full, double dark)
        {
            foreach (var k in kinds) { k.NNear = k.NFar = k.NDark = k.NDarkNear = 0; int c = 0; if (k.Near.Length < w.Trees.Count * 8) { c = w.Trees.Count * 8; k.Near = new float[c]; k.Far = new float[c]; k.Dark = new float[c]; } }
            double sn = Math.Sin(half), cs = Math.Cos(half);
            for (int pass = 0; pass < 2; pass++)            // those near enough for the first shadow step come first
                for (int i = 0; i < w.Trees.Count; i++)
                {
                    var t = w.Trees[i]; double dx = t.X - e.X, dy = t.Y + t.Size * 0.5 - e.Y, dz = t.Z - e.Z, d2 = dx * dx + dy * dy + dz * dz, r = t.Size * 0.75; var k = kinds[t.Kind]; double d = Math.Sqrt(d2);
                    if (d < dark && (d < 62) == (pass == 0)) { Put(k.Dark, k.NDark++, t); if (pass == 0) k.NDarkNear++; }
                    if (pass == 1) continue;
                    double along = dx * fx + dy * fy + dz * fz, side = Math.Sqrt(Math.Max(0, d2 - along * along));
                    if (side * cs - along * sn > r && d > r) continue;                                  // out of the picture
                    if (d < full) Put(k.Near, k.NNear++, t); else Put(k.Far, k.NFar++, t);
                }
        }
        static void Put(float[] a, int i, Tree t) { i *= 8; a[i] = t.X; a[i + 1] = t.Y; a[i + 2] = t.Z; a[i + 3] = t.Size; a[i + 4] = t.Turn; a[i + 5] = t.Tint; a[i + 6] = t.Kind; a[i + 7] = 0; }

        static float[] Invert(float[] m)
        {
            var a = new double[4, 8]; for (int r = 0; r < 4; r++) { for (int c = 0; c < 4; c++) a[r, c] = m[c * 4 + r]; a[r, 4 + r] = 1; }
            for (int i = 0; i < 4; i++)
            {
                int p = i; for (int r = i + 1; r < 4; r++) if (Math.Abs(a[r, i]) > Math.Abs(a[p, i])) p = r;
                if (p != i) for (int c = 0; c < 8; c++) { double q = a[i, c]; a[i, c] = a[p, c]; a[p, c] = q; }
                double d = a[i, i]; if (Math.Abs(d) < 1e-30) d = 1e-30; for (int c = 0; c < 8; c++) a[i, c] /= d;
                for (int r = 0; r < 4; r++) if (r != i) { double q = a[r, i]; for (int c = 0; c < 8; c++) a[r, c] -= q * a[i, c]; }
            }
            var o = new float[16]; for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) o[c * 4 + r] = (float)a[r, 4 + c]; return o;
        }
    }
}
