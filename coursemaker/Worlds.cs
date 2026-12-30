// GT5 Course Maker: builds the 3D world of the newest road on a thread of its own. While the road is being pulled the
// newest wish wins and only the road and the land are made anew; when it rests, all of it.
using System;
using System.Collections.Generic;
using System.Threading;

namespace Gt5CourseMaker
{
    class Worlds
    {
        class Wish { public StoredRoad R; public Theme T; public uint Seed; public string Title; public bool All; }
        readonly object gate = new object(); Wish next; Thread thread; bool stop; World now;
        public World Now { get { return now; } }
        public event Action Ready;                          // called on the builder's thread
        public double Took;

        public void Want(StoredRoad r, Theme t, uint seed, string title, bool all)
        {
            lock (gate)
            {
                next = new Wish { R = r, T = t, Seed = seed, Title = title, All = all };
                if (thread == null) { thread = new Thread(Loop) { IsBackground = true, Name = "World", Priority = ThreadPriority.BelowNormal }; thread.Start(); }
                Monitor.PulseAll(gate);
            }
        }
        public World Make(StoredRoad r, Theme t, uint seed, string title) { return now = World.Build(r, t, seed, title, true); }
        public void Close() { lock (gate) { stop = true; Monitor.PulseAll(gate); } }

        void Loop()
        {
            while (true)
            {
                Wish w; lock (gate) { while (next == null && !stop) Monitor.Wait(gate); if (stop) return; w = next; next = null; }
                try { var c = System.Diagnostics.Stopwatch.StartNew(); now = World.Build(w.R, w.T, w.Seed, w.Title, w.All, now); Took = c.Elapsed.TotalMilliseconds; } catch (Exception e) { System.Diagnostics.Trace.WriteLine(e); continue; }
                var h = Ready; if (h != null) h();
            }
        }
    }

    // How fast a car takes each place of the lap: what the bends allow, with braking before them and power after them.
    class Pace
    {
        public readonly double[] V; public readonly double Length, Lap; readonly double step; readonly bool closed;
        public Pace(World w)
        {
            closed = w.R.Closed; Length = w.Length; int n = Math.Max(8, (int)(Length / 4)); step = Length / n; V = new double[n]; double grip = w.T.Surface == 2 ? 0.55 : w.T.Surface == 1 ? 0.75 : 1.15, top = w.T.Surface == 0 ? 68 : 46;
            for (int i = 0; i < n; i++) { double x, y, z, dx, dy, dz, k; w.On(i * step, 0, out x, out y, out z, out dx, out dy, out dz, out k); V[i] = Math.Min(top, Math.Sqrt(grip * 9.81 / Math.Max(1e-4, Math.Abs(k)))); }
            for (int pass = 0; pass < 2; pass++)
            {
                for (int i = n * 2 - 1; i >= 0; i--) { int a = i % n, b = (a + 1) % n; if (!closed && b == 0) continue; V[a] = Math.Min(V[a], Math.Sqrt(V[b] * V[b] + 2 * 9.81 * grip * 0.8 * step)); }
                for (int i = 0; i < n * 2; i++) { int a = i % n, b = (a + 1) % n; if (!closed && b == 0) continue; double push = Math.Min(5.2 * Math.Min(1, grip), 300 / Math.Max(8, V[a])); V[b] = Math.Min(V[b], Math.Sqrt(V[a] * V[a] + 2 * push * step)); }
            }
            double t = 0; foreach (double v in V) t += step / Math.Max(1, v); Lap = t;
        }
        public double At(double s) { int n = V.Length; double u = s / step; int i = (int)Math.Floor(u); double f = u - i; i = ((i % n) + n) % n; int j = closed ? (i + 1) % n : Math.Min(n - 1, i + 1); return V[i] + (V[j] - V[i]) * f; }
    }
}
