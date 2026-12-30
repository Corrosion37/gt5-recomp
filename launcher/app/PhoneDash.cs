// Phone dashboard: the page the game hands out in the home network (GT5\src\gt5_dashboard.cpp). Here it is switched on, its address is
// shown with a code for the phone's camera, and Windows' firewall lets the phone in once the player says so.
using System;
using System.Collections;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Reflection;
using System.Text;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Shapes;

namespace Gt5Launcher
{
    static class PhoneDash
    {
        const string Key = "GT5_DASHBOARD", RuleName = "GT5 phone dashboard";
        static Shell S; static Border place; static int net;
        static Door door = Door.Asking;
        public enum Door { Asking, Open, Shut, Blocked }              // Shut: Windows asks when the game opens it. Blocked: it was told no once

        public static void Open(Shell s)
        {
            S = s; net = 0; place = new Border(); door = Door.Asking;
            s.Sheet2(T.Get("ph"), new Scroll(place), 560, -640, delegate { place = null; });
            Fill(); Look();
        }
        static int Port { get { int p; return int.TryParse(S.A.S.Get("GT5_DASHBOARD_PORT"), out p) && p >= 1024 && p <= 65535 ? p : 5505; } }

        static void Fill()
        {
            if (place == null) return;
            var A = S.A; var l = new RowList(); bool on = A.S.Get(Key) == "1"; var nets = Networks(A.Look);
            var sw = new Switch(on);
            sw.Changed += delegate (bool now) { A.S.Set(Key, now ? "1" : ""); A.Saved(Key); Fill(); };
            if (on) l.Add(T.Get("ph"), null, sw);
            else
            {
                l.Children.Add(new Border { Child = Phone(Miles(A)), Margin = new Thickness(0, 4, 0, 22) });
                l.Children.Add(new Btn(T.Get("cl.turn"), Look2.Main, delegate { A.S.Set(Key, "1"); A.Saved(Key); Fill(); }) { MinWidth = 150, HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 0, 0, 8) });
            }
            if (on)
            {
                if (door != Door.Asking) l.Add(T.Get("ph.fire"), null, door == Door.Open ? (Value)new Word(T.Get("ph.in")) : new Buttons(new Btn(T.Get("ph.let"), Look2.Plain, LetIn)));
                if (nets.Count > 1)
                {
                    var names = new List<string>(); foreach (var n in nets) names.Add(n.Value);
                    var d = new Drop(names.ToArray(), Math.Min(net, nets.Count - 1), null); d.Changed += delegate (int i) { net = i; Fill(); };
                    l.Add(T.Get("ph.net"), null, d);
                }
                if (nets.Count == 0) { var t = Ui.Label(T.Get("ph.none"), 15, Ui.Dim); t.HorizontalAlignment = HorizontalAlignment.Center; t.Margin = new Thickness(0, 40, 0, 40); l.Children.Add(t); }
                else
                {
                    string at = "http://" + nets[Math.Min(net, nets.Count - 1)].Key + ":" + Port;
                    l.Children.Add(new Border { Child = Code(at, 232), Background = Brushes.White, CornerRadius = new CornerRadius(10), HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 24, 0, 14) });
                    var a = Ui.Bold(at, 20, Ui.Text); a.HorizontalAlignment = HorizontalAlignment.Center; l.Children.Add(a);
                    var how = Ui.Label(T.Get("ph.how"), 13.5, Ui.Dim); how.HorizontalAlignment = HorizontalAlignment.Center; how.Margin = new Thickness(0, 6, 0, 8); l.Children.Add(how);
                }
            }
            var stops = new List<Stop>(); if (place.Child != null) Ui.Stops(place, stops);
            int row = Math.Max(0, stops.IndexOf(S.Current)); bool keys = S.ByKeys;        // the keys stay on their row
            place.Child = l; S.Settle();
            stops.Clear(); Ui.Stops(l, stops);
            if (S.Layers <= 1 && stops.Count > 0) S.Put(stops[Math.Min(row, stops.Count - 1)], keys);
        }

        // This PC's addresses in a home network: first the one the way out goes through (not a VPN's), 192.168.x before the others.
        public static List<KeyValuePair<string, string>> Networks(bool look)
        {
            if (look) return new List<KeyValuePair<string, string>> { new KeyValuePair<string, string>("192.168.1.20", "Wi-Fi") };
            var found = new List<KeyValuePair<int, KeyValuePair<string, string>>>();
            try
            {
                foreach (var ni in NetworkInterface.GetAllNetworkInterfaces())
                {
                    if (ni.OperationalStatus != OperationalStatus.Up || ni.NetworkInterfaceType == NetworkInterfaceType.Loopback) continue;
                    var ip = ni.GetIPProperties(); bool way = false;
                    foreach (var g in ip.GatewayAddresses) way |= g.Address.AddressFamily == AddressFamily.InterNetwork && !g.Address.Equals(System.Net.IPAddress.Any);
                    foreach (var ua in ip.UnicastAddresses)
                    {
                        if (ua.Address.AddressFamily != AddressFamily.InterNetwork) continue;
                        byte[] b = ua.Address.GetAddressBytes();
                        bool usual = b[0] == 192 && b[1] == 168;
                        if (!usual && b[0] != 10 && !(b[0] == 172 && b[1] >= 16 && b[1] < 32)) continue;
                        bool card = ni.NetworkInterfaceType == NetworkInterfaceType.Ethernet || ni.NetworkInterfaceType == NetworkInterfaceType.Wireless80211 || ni.NetworkInterfaceType == NetworkInterfaceType.GigabitEthernet;
                        found.Add(new KeyValuePair<int, KeyValuePair<string, string>>((way ? 0 : 4) + (card ? 0 : 2) + (usual ? 0 : 1), new KeyValuePair<string, string>(ua.Address.ToString(), ni.Name + "  " + ua.Address)));
                    }
                }
            }
            catch (NetworkInformationException) { }
            var list = new List<KeyValuePair<string, string>>();
            for (int rank = 0; rank < 8; rank++) foreach (var f in found) if (f.Key == rank) list.Add(f.Value);
            return list;
        }

        // -- Windows' firewall --
        static void Look()
        {
            var A = S.A;
            if (A.Look) { door = Door.Shut; Fill(); return; }
            string exe = A.P.Exe; int port = Port;
            ThreadPool.QueueUserWorkItem(delegate { var d = Ask(exe, port); A.Later(delegate { if (place == null || d == door) return; door = d; Fill(); }); });
        }
        // What Windows' own list of rules says about the game's program (reading it needs no rights). Can't be read: nothing is said.
        public static Door Ask(string exe, int port)
        {
            try
            {
                object fire = Activator.CreateInstance(Type.GetTypeFromProgID("HNetCfg.FwPolicy2")); int now = Convert.ToInt32(Get(fire, "CurrentProfileTypes")); bool open = false;
                foreach (object r in (IEnumerable)Get(fire, "Rules"))
                {
                    string app = Get(r, "ApplicationName") as string;
                    if (app == null || !string.Equals(Environment.ExpandEnvironmentVariables(app), exe, StringComparison.OrdinalIgnoreCase)) continue;
                    int proto = Convert.ToInt32(Get(r, "Protocol"));
                    if (!Convert.ToBoolean(Get(r, "Enabled")) || Convert.ToInt32(Get(r, "Direction")) != 1 || (proto != 6 && proto != 256)) continue;   // incoming, TCP or any
                    if ((Convert.ToInt32(Get(r, "Profiles")) & now) == 0) continue;          // for another kind of network than this one
                    string ports = Get(r, "LocalPorts") as string;
                    if (!string.IsNullOrEmpty(ports) && ports != "*" && Array.IndexOf(ports.Split(','), port.ToString()) < 0) continue;
                    if (Convert.ToInt32(Get(r, "Action")) == 0) return Door.Blocked;       // a no counts for more than any yes
                    open = true;
                }
                return open ? Door.Open : Door.Shut;
            }
            catch (Exception) { return Door.Asking; }
        }
        static object Get(object o, string name) { return o.GetType().InvokeMember(name, BindingFlags.GetProperty, null, o, null); }

        // The rule: this program, this port, only from the same network. Windows asks the player once whether it may be written.
        // An old "no" of the player's for the game goes first: it would count for more.
        public static string Command(string exe, int port, bool blocked)
        {
            string add = "netsh advfirewall firewall add rule name=\"" + RuleName + "\" dir=in action=allow protocol=tcp " + (blocked ? "" : "localport=" + port + " ") + "remoteip=localsubnet program=\"" + exe + "\"";
            return blocked ? "netsh advfirewall firewall delete rule name=all dir=in protocol=tcp program=\"" + exe + "\" & " + add : add;
        }
        static void LetIn()
        {
            var A = S.A; string exe = A.P.Exe; int port = Port; bool blocked = door == Door.Blocked;
            if (A.Look || exe.IndexOf('%') >= 0) return;
            ThreadPool.QueueUserWorkItem(delegate
            {
                bool no = false;
                try
                {
                    var i = new ProcessStartInfo(System.IO.Path.Combine(Environment.SystemDirectory, "cmd.exe"), "/d /s /c \"" + Command(exe, port, blocked) + "\"") { UseShellExecute = true, Verb = "runas", WindowStyle = ProcessWindowStyle.Hidden };
                    using (var p = Process.Start(i)) if (p != null) p.WaitForExit(20000);
                }
                catch (Win32Exception) { no = true; }                 // the player said no
                var d = Ask(exe, port);
                A.Later(delegate { if (d != Door.Open && !no) A.Say(T.Get("ph.f")); if (place != null) { door = d; Fill(); } });
            });
        }

        static bool Miles(Hub A) { string u = A.S.Get("GT5_UNIT_SPEED"); return u == "mph" || (u != "kmh" && !System.Globalization.RegionInfo.CurrentRegion.IsMetric); }
        // What the phone shows, drawn: the same places and colours as the page's own (gt5_dashboard_page.h).
        static FrameworkElement Phone(bool miles)
        {
            var c = new Canvas { Width = 440, Height = 214 };
            Action<FrameworkElement, double, double> put = delegate (FrameworkElement e, double x, double y) { Canvas.SetLeft(e, x); Canvas.SetTop(e, y); c.Children.Add(e); };
            Action<string, double, double, double, Brush> word = delegate (string t, double size, double x, double y, Brush b) { put(Ui.Bold(t, size, b), x, y); };
            Func<int, SolidColorBrush> of = delegate (int rgb) { var b = new SolidColorBrush(Ui.Rgb(rgb)); b.Freeze(); return b; };
            Brush white = of(0xF3F4F6), grey = of(0x9197A3), dark = of(0x1F222A), red = of(0xE1222B), amber = of(0xF2A72E), green = of(0x45C878);
            for (int i = 0; i < 30; i++) put(new Border { Width = 11, Height = 20, CornerRadius = new CornerRadius(2), Background = i >= 23 ? dark : i < 19 ? white : amber }, 20 + i * 13.4, 18);
            word(T.Get("ph.lap"), 11, 20, 56, grey); word("3 / 5", 25, 20, 69, white);
            word("1:24.3", 30, 20, 112, white); word("\u22120.21", 17, 20, 150, green);
            put(new Border { Width = 7, Height = 92, CornerRadius = new CornerRadius(2), Background = dark }, 158, 56);
            var g = Ui.Bold("4", 80, white); g.Width = 100; g.TextAlignment = TextAlignment.Center; put(g, 170, 45);
            put(new Border { Width = 7, Height = 92, CornerRadius = new CornerRadius(2), Background = dark }, 275, 56); put(new Border { Width = 7, Height = 74, CornerRadius = new CornerRadius(2), Background = green }, 275, 74);
            var v = new StackPanel { Orientation = Orientation.Horizontal, Width = 140 }; v.Children.Add(Ui.Bold(miles ? "116" : "187", 34, white)); v.Children.Add(new Border { Child = Ui.Label(miles ? "mph" : "km/h", 12, grey), Margin = new Thickness(6, 20, 0, 0) }); put(v, 168, 153);
            word("P2", 25, 372, 69, white);
            for (int i = 0; i < 4; i++) { put(new Border { Width = 15, Height = 27, CornerRadius = new CornerRadius(3), Background = dark }, 366 + i % 2 * 22, 112 + i / 2 * 32); double h = i < 2 ? 21 : 24; put(new Border { Width = 15, Height = h, CornerRadius = new CornerRadius(3), Background = i == 0 ? amber : white }, 366 + i % 2 * 22, 112 + i / 2 * 32 + 27 - h); }
            put(new Border { Width = 96, Height = 7, CornerRadius = new CornerRadius(2), Background = dark }, 324, 188); put(new Border { Width = 62, Height = 7, CornerRadius = new CornerRadius(2), Background = white }, 324, 188);
            return new Border { Child = c, Background = of(0x0F1013), BorderBrush = of(0x3A3F4B), BorderThickness = new Thickness(5), CornerRadius = new CornerRadius(22), HorizontalAlignment = HorizontalAlignment.Center, IsHitTestVisible = false };
        }
        static FrameworkElement Code(string text, double size)
        {
            var m = Qr.Make(text); int n = m.GetLength(0); var g = new StreamGeometry();
            using (var c = g.Open())
                for (int y = 0; y < n; y++)
                    for (int x = 0; x < n; x++)
                    {
                        if (!m[y, x]) continue;
                        int to = x; while (to < n && m[y, to]) to++;                 // dark ones beside each other in one piece: no seams
                        c.BeginFigure(new Point(x + 4, y + 4), true, true);
                        c.LineTo(new Point(to + 4, y + 4), false, false); c.LineTo(new Point(to + 4, y + 5), false, false); c.LineTo(new Point(x + 4, y + 5), false, false);
                        x = to;
                    }
            double one = Math.Floor(size / (n + 8)); g.Transform = new ScaleTransform(one, one); g.Freeze();
            var p = new Path { Data = g, Fill = Brushes.Black, Width = one * (n + 8), Height = one * (n + 8), SnapsToDevicePixels = true };
            RenderOptions.SetEdgeMode(p, EdgeMode.Aliased);
            return p;
        }

        // For the pictures.
        public static void Show(Shell s, Action<string> shot)
        {
            string was = s.A.S.Get(Key);
            s.A.S.Set(Key, ""); Open(s); shot("phone_off"); s.CloseAll();
            s.A.S.Set(Key, "1"); Open(s); shot("phone"); door = Door.Open; Fill(); shot("phone_open"); s.CloseAll();
            s.A.S.Set(Key, was);
        }
    }

    // A QR code for an address: version 3 (29 x 29), error correction M, bytes. Up to 42 letters.
    static class Qr
    {
        const int N = 29, Data = 44, Check = 26;
        public static bool[,] Make(string text)
        {
            byte[] t = Encoding.ASCII.GetBytes(text);
            if (t.Length > Data - 2) throw new ArgumentException("too long for this code");
            var bits = new List<bool>();
            Put(bits, 4, 4); Put(bits, t.Length, 8); foreach (byte b in t) Put(bits, b, 8);
            for (int i = 0; i < 4 && bits.Count < Data * 8; i++) bits.Add(false);
            while (bits.Count % 8 != 0) bits.Add(false);
            for (int pad = 0xEC; bits.Count < Data * 8; pad ^= 0xEC ^ 0x11) Put(bits, pad, 8);
            var d = new byte[Data]; for (int i = 0; i < bits.Count; i++) if (bits[i]) d[i / 8] |= (byte)(0x80 >> i % 8);
            foreach (byte b in Rest(d)) Put(bits, b, 8);

            var used = new bool[N, N]; var m = new bool[N, N];
            Eye(m, used, 0, 0); Eye(m, used, 0, N - 7); Eye(m, used, N - 7, 0);
            for (int i = 8; i < N - 8; i++) { m[6, i] = m[i, 6] = i % 2 == 0; used[6, i] = used[i, 6] = true; }
            for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) { m[22 + y, 22 + x] = Math.Max(Math.Abs(x), Math.Abs(y)) != 1; used[22 + y, 22 + x] = true; }
            for (int i = 0; i < 9; i++) used[8, i] = used[i, 8] = true;
            for (int i = 0; i < 8; i++) used[8, N - 1 - i] = used[N - 1 - i, 8] = true;
            m[N - 8, 8] = true;
            int at = 0; bool up = true;
            for (int x = N - 1; x > 0; x -= 2, up = !up)
            {
                if (x == 6) x--;                                          // the dotted line has a column of its own
                for (int k = 0; k < N; k++)
                    for (int s = 0; s < 2; s++) { int y = up ? N - 1 - k : k; if (!used[y, x - s]) { m[y, x - s] = at < bits.Count && bits[at]; at++; } }
            }
            bool[,] best = null; int least = int.MaxValue;
            for (int mask = 0; mask < 8; mask++)
            {
                var o = (bool[,])m.Clone();
                for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) if (!used[y, x] && Turns(mask, y, x)) o[y, x] = !o[y, x];
                Format(o, mask);
                int p = Penalty(o); if (p < least) { least = p; best = o; }
            }
            return best;
        }
        static void Put(List<bool> l, int v, int n) { for (int i = n - 1; i >= 0; i--) l.Add((v >> i & 1) != 0); }
        static void Eye(bool[,] m, bool[,] used, int y0, int x0)
        {
            for (int y = -1; y <= 7; y++)
                for (int x = -1; x <= 7; x++)
                {
                    int a = y0 + y, b = x0 + x; if (a < 0 || b < 0 || a >= N || b >= N) continue;
                    int ring = Math.Max(Math.Abs(y - 3), Math.Abs(x - 3)); used[a, b] = true; m[a, b] = ring != 2 && ring != 4;
                }
        }
        static bool Turns(int mask, int y, int x)
        {
            switch (mask)
            {
                case 0: return (y + x) % 2 == 0;
                case 1: return y % 2 == 0;
                case 2: return x % 3 == 0;
                case 3: return (y + x) % 3 == 0;
                case 4: return (y / 2 + x / 3) % 2 == 0;
                case 5: return y * x % 2 + y * x % 3 == 0;
                case 6: return (y * x % 2 + y * x % 3) % 2 == 0;
                default: return ((y + x) % 2 + y * x % 3) % 2 == 0;
            }
        }
        // Which correction and which mask, twice.
        static void Format(bool[,] m, int mask)
        {
            int v = mask << 10; for (int i = 14; i >= 10; i--) if ((v >> i & 1) != 0) v ^= 0x537 << (i - 10);     // level M is 00
            v = (mask << 10 | v) ^ 0x5412;
            for (int i = 0; i < 15; i++)
            {
                bool b = (v >> i & 1) != 0;
                if (i < 6) m[i, 8] = b; else if (i < 8) m[i + 1, 8] = b; else m[N - 15 + i, 8] = b;
                if (i < 8) m[8, N - 1 - i] = b; else m[8, i == 8 ? 7 : 14 - i] = b;
            }
        }
        // What the eye of a camera finds hard: long stripes, blocks, what looks like a corner, too dark or too light.
        static int Penalty(bool[,] m)
        {
            int p = 0, dark = 0;
            for (int turn = 0; turn < 2; turn++)
                for (int a = 0; a < N; a++)
                {
                    int run = 0, last = 0;
                    for (int b = 0; b < N; b++)
                    {
                        bool on = turn == 0 ? m[a, b] : m[b, a];
                        run = b > 0 && on == (turn == 0 ? m[a, b - 1] : m[b - 1, a]) ? run + 1 : 1;
                        if (run == 5) p += 3; else if (run > 5) p++;
                        last = (last << 1 | (on ? 1 : 0)) & 0x7FF;
                        if (b >= 10 && (last == 0x5D0 || last == 0x05D)) p += 40;
                        if (turn == 0 && on) dark++;
                    }
                }
            for (int y = 1; y < N; y++) for (int x = 1; x < N; x++) if (m[y, x] == m[y - 1, x] && m[y, x] == m[y, x - 1] && m[y, x] == m[y - 1, x - 1]) p += 3;
            return p + 10 * (Math.Abs(dark * 20 - N * N * 10) / (N * N));
        }
        // Reed and Solomon's check bytes.
        static byte[] Rest(byte[] d)
        {
            var exp = new int[512]; var log = new int[256];
            for (int i = 0, v = 1; i < 255; i++) { exp[i] = exp[i + 255] = v; log[v] = i; v <<= 1; if (v > 255) v ^= 0x11D; }
            var g = new int[Check + 1]; g[0] = 1;                         // (x - 1)(x - 2)(x - 4)...
            for (int i = 0; i < Check; i++) for (int j = i + 1; j > 0; j--) if (g[j - 1] != 0) g[j] ^= exp[log[g[j - 1]] + i];
            var r = new byte[Check];
            foreach (byte b in d)
            {
                int f = b ^ r[0]; Array.Copy(r, 1, r, 0, Check - 1); r[Check - 1] = 0;
                if (f != 0) for (int j = 0; j < Check; j++) if (g[j + 1] != 0) r[j] ^= (byte)exp[log[g[j + 1]] + log[f]];
            }
            return r;
        }
    }
}
