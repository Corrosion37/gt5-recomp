// What the rows of the settings pages do. Which rows there are, their names and values are written in one place for this launcher and
// the game's own menu (GT5/config/settings.toml; SettingsTable.cs is made from it): nothing here knows a setting by name except
// where only this PC knows the values (its screens' sizes and rates, its monitors) or a value needs something fetched first.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text.RegularExpressions;

namespace Gt5Launcher
{
    class SetChoice
    {
        public string Value = "", When = "";        // "a|b": a is written, b means the same
        public string[] Name = new string[0];       // en, zh, es, pt-br, fr, it, de, ru; an empty one = as in English
        public string[] Sets;                       // "KEY=value" for each switch this choice stands for (with a Key of the row's own: written along with it)
        public bool Hidden;                         // in the list only while it is the one in force
    }
    class SetRow
    {
        public string Id = "", Place = "", Group = "", Kind = "choice", Key = "", Default = "", When = "", Source = "", Unit = "", On = "1", Off = "", Hint = "";
        public string[] Name = new string[0], GroupName = new string[0];
        public string[] Opens;                      // while it is on: the word on a button beside it (OpenParts.cs)
        public SetChoice[] Choices = new SetChoice[0];
        public int Order;
        public bool Live;
        public double Min, Max = 100, Step = 1, Shown;
    }

    // One value of a row as this PC has it: what it writes, and what has to stand for it to be the one in force.
    class Pick
    {
        public string Name; public string[][] Sets, Is;
        public Pick(string name, params string[][] sets) { Name = name; Sets = Is = sets; }
    }

    class Rows
    {
        readonly Hub A;
        public Rows(Hub a) { A = a; }
        Settings S { get { return A.S; } }

        // The words of When: all have to hold; "!" in front of one: not.
        public bool There(string when)
        {
            foreach (string w in (when ?? "").Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries))
            {
                bool not = w[0] == '!';
                if (Array.Exists((not ? w.Substring(1) : w).Split('+'), Holds) == not) return false;      // (one+other: one of them is enough)
            }
            return true;
        }
        Screen1 Here() { return Screens.Chosen(S.Get("PS3_MONITOR")); }
        static bool OneOf(string v, string list)
        {
            v = (v ?? "").Trim();
            foreach (string s in (list ?? "").Split('|')) if (v.Equals(s.Trim(), StringComparison.OrdinalIgnoreCase)) return true;
            return false;
        }
        static string First(string list) { int i = (list ?? "").IndexOf('|'); return i < 0 ? list ?? "" : list.Substring(0, i); }
        bool Holds(string w)
        {
            switch (w)
            {
                case "rtx": return A.Gpu.Rtx;
                case "nvidia": return A.Gpu.Named("NVIDIA");
                case "amd": return A.Gpu.Named("AMD") || A.Gpu.Named("Radeon");
                case "vulkan": return A.Game.VulkanChosen();
                case "dx12": case "fsr": case "xess": return !A.Game.VulkanChosen();       // AMD's and Intel's upscalers run on any card, with DirectX 12
                case "vulkanbuilt": return Game.VulkanBuilt(A.P);
                case "monitors2": return Screens.All().Count > 1;
                case "wide": { var s = Here(); return s.W * 9 > s.H * 16 + s.H / 4; }
                case "hdr": return Screens.Hdr(Here());
                case "wheel": return A.Devices.Wheel;
                case "sony": return A.Devices.Sony;
                case "xbox": return A.Devices.Xbox;
                case "windows": return true;
                case "fg3": case "fg4": return !A.Game.VulkanChosen() && !OnePicture();
            }
            int e = w.IndexOf('=');                                     // KEY=a|b: how another row stands; lang=a|b: the game's language
            if (e == 4 && w.StartsWith("lang=")) { string g = S.Get("PS3_LANG").Trim(); return OneOf(g == "" ? T.WindowsGame() : g, w.Substring(5)); }
            if (w == "GT5_LAN=1") return A.Lan.Ready();                   // an online party turns it on for the game by itself: chosen before one, too
            if (e > 0) return OneOf(S.Get(w.Substring(0, e)), w.Substring(e + 1));
            return false;
        }

        // Frame generation can only put one picture between two here, as the game decides it (rsx_framegen.c: fg_method_read,
        // rsx_fg_most): NVIDIA's on an RTX 40 (an RTX 50 makes up to three), and AMD's. The built-in one, which also stands in
        // where the other's files are missing or the card can't run it, makes up to three.
        bool OnePicture()
        {
            string m = S.Get("LD_FG_METHOD").Trim().ToLowerInvariant();
            if (m == "fsr") return A.Parts.For("LD_FG_METHOD", "fsr") == null;             // null: its files are there
            if (m != "" && m != "dlss") return false;
            if (!A.Gpu.RtxFrameGen || A.Parts.For("LD_FG_METHOD", "dlss") != null) return false;
            if (!System.IO.File.Exists(System.IO.Path.Combine(System.IO.Path.GetDirectoryName(A.P.Exe), "nvngx_dlssg.dll"))) return false;
            return !A.Gpu.FgAddOn && (!A.Gpu.Named("RTX 50") || A.Gpu.Named("RTX 5000"));                      // (an RTX 5000 is an older workstation card)
        }

        public List<SetRow> Of(string place)
        {
            var l = new List<SetRow>();
            foreach (var r in SettingsTable.Rows) if (r.Place == place && There(r.When) && (r.Kind != "choice" || r.Source == "controllers" || Picks(r).Count > 1)) l.Add(r);
            l.Sort(delegate (SetRow a, SetRow b) { return a.Order.CompareTo(b.Order); });
            return l;
        }
        // A word both menus use (SettingsTable.Words), by its English one.
        public static string Word(string english)
        {
            foreach (var w in SettingsTable.Words) if (w[0] == english) return T.Of(w);
            return english;
        }

        // -- the values --
        static string[] Pair(string s) { int i = s.IndexOf('='); return i < 0 ? new[] { s, "" } : new[] { s.Substring(0, i), s.Substring(i + 1) }; }
        public List<Pick> Picks(SetRow r)
        {
            switch (r.Source)
            {
                case "resolutions": return Resolutions(r.Key);
                case "rates": return Rates(r.Key);
                case "monitors": return Monitors(r.Key);
                case "languages": return Languages(r.Key);
                case "controllers": return Controllers(r.Key);
            }
            var l = new List<Pick>();
            // What a value comes to that can't be had here (4x frame generation where only 2x works): it stands in the place of the one it is.
            var instead = new List<Pick>();
            foreach (var c in r.Choices) if (c.Hidden && c.When != "" && There(c.When)) { var p = Of(r, c); if (In(p) && Chosen(p)) instead.Add(p); }
            var offered = new List<Pick>(); foreach (var c in r.Choices) if (!c.Hidden && There(c.When)) offered.Add(Of(r, c));
            foreach (var c in r.Choices)
            {
                var p = Of(r, c);
                if (c.Hidden && c.When != "") continue;
                var same = instead.Find(delegate (Pick x) { return x.Name == p.Name; });
                if (same != null && There(c.When)) { l.Add(same); instead.Remove(same); continue; }
                // A value that isn't offered here (any more) stays in the list as long as the player has it.
                if ((c.Hidden || !There(c.When)) && !(r.Source != "quality" && instead.Count == 0 && In(p) && Chosen(p) && !Stood(l) && !Stood(offered))) continue;
                l.Add(p);
            }
            l.AddRange(instead);
            if (r.Source == "looks") Looks(l);
            if (r.Source == "hud") Huds(l, r.Key);
            return l;
        }
        // One of its switches is really set: it isn't only in force because nothing is.
        bool Chosen(Pick p) { foreach (var s in p.Is) if (S.Get(s[0]).Trim() != "") return true; return false; }
        // One in the list already stands for what is set.
        bool Stood(List<Pick> l) { foreach (var x in l) if (In(x)) return true; return false; }
        static Pick Of(SetRow r, SetChoice c)
        {
            var sets = new List<string[]>(); var iss = new List<string[]>();
            if (r.Key != "") { sets.Add(new[] { r.Key, First(c.Value) }); iss.Add(new[] { r.Key, c.Value }); }
            if (c.Sets != null) foreach (string s in c.Sets) { var k = Pair(s); sets.Add(new[] { k[0], First(k[1]) }); if (r.Key == "") iss.Add(k); }
            return new Pick(r.Key == "PS3_NP_COUNTRY" && c.Value != "" ? Country(c.Value) : T.Of(c.Name), sets.ToArray()) { Is = iss.ToArray() };
        }
        // "es": "ES  España", as Windows writes the country in its own language.
        static string Country(string code)
        {
            code = code.ToUpperInvariant();
            try { return code + "  " + new RegionInfo(code).NativeName; } catch (ArgumentException) { return code; }
        }
        // It is the one in force.
        bool In(Pick p)
        {
            foreach (var s in p.Is) if (!OneOf(Now(s[0]), s[1])) return false;
            return p.Is.Length > 0;
        }
        // The first whose switches all stand as it would set them; -1: none (a value written by hand).
        public int At(SetRow r, List<Pick> l)
        {
            if (r.Source == "quality") return Quality(l);
            for (int i = 0; i < l.Count; i++) if (In(l[i])) return i;
            // Nothing set here and nothing in the list for that: what the game does by itself.
            string q = r.Key != "" && S.Get(r.Key).Trim() == "" ? ByItself(r.Key) : null;
            if (q != null) for (int i = 0; i < l.Count; i++) if (l[i].Is.Length == 1 && OneOf(q, l[i].Is[0][1])) return i;
            return r.Source != "" && r.Key != "" ? AtHere(r) : -1;
        }

        // -- Quality --
        static bool Unset(string v) { v = (v ?? "").Trim(); return v == "" || v.Equals("auto", StringComparison.OrdinalIgnoreCase); }
        // The step this card has when nothing is chosen (the game has the same rule): by its own memory.
        public int OwnStep { get { int mb = A.Gpu.Mb; return mb < 3 * 1024 ? 1 : mb < 9728 ? 2 : 3; } }
        static SetRow QualityRow() { foreach (var r in SettingsTable.Rows) if (r.Source == "quality") return r; return null; }
        // What a switch that isn't set comes to: what the game found right for this PC in the last races (scratch\measured_pc.txt), before the
        // first one what it starts with on such a card (gt5_auto.h: start), for the others what the card's step of Quality says; null: neither.
        string ByItself(string key)
        {
            int at = Array.IndexOf(Own, key);
            if (at < 0) return OfQuality(key);
            int[] p = Measured();
            int mb = A.Gpu.Mb, k = mb < 3000 ? 0 : mb < 5500 ? 1 : mb < 9500 ? 2 : 3;
            switch (at)
            {
                case 0: int first; return (p != null ? p[0] : int.TryParse(S.Get("LD_RES_FIRST"), out first) && first >= 240 ? first : 9999).ToString(CultureInfo.InvariantCulture);
                case 1: return new[] { "standard", "high", "ultra" }[p != null ? p[1] : k == 0 ? 0 : k == 3 ? 2 : 1];
                case 2: return (1 << (p != null ? p[2] : k >= 2 ? 1 : 0)).ToString(CultureInfo.InvariantCulture);
                case 3: return new[] { "100", "130", "160", "200" }[p != null ? p[3] : 0];
                default: return (4 << (p != null ? p[4] : 2)).ToString(CultureInfo.InvariantCulture);
            }
        }
        static readonly string[] Own = { "LD_RES_TARGET", "LD_SHADOWS", "LD_REFLECTIONS", "PS3_DETAIL_DIST", "LD_ANISO" };
        // Lines, shadows, reflections, distance, filter; null: no race measured yet.
        int[] Measured()
        {
            try
            {
                string f = Path.Combine(A.P.Gt5, "scratch", "measured_pc.txt");
                if (!File.Exists(f)) return null;
                string t = File.ReadAllText(f);
                var m = Regex.Match(t, @"\nplan (\d+) (\d+) (\d+) (\d+) "); var v = Regex.Match(t, @"\nview (\d+) ");
                if (!t.StartsWith("gt5 measured on this PC, ") || !m.Success) return null;
                Func<int, int, int> n = delegate (int i, int most) { return Math.Min(most, int.Parse(m.Groups[i].Value, CultureInfo.InvariantCulture)); };
                return new[] { n(1, 4320), n(2, 2), n(3, 3), n(4, 3), v.Success ? Math.Min(2, int.Parse(v.Groups[1].Value, CultureInfo.InvariantCulture)) : 2 };
            }
            catch { return null; }
        }
        // What the card's own step of Quality gives a switch; null: Quality has nothing to do with it.
        string OfQuality(string key)
        {
            var q = QualityRow();
            if (q == null) return null;
            foreach (string s in q.Choices[Math.Min(OwnStep, q.Choices.Length - 1)].Sets) { var k = Pair(s); if (k[0].Equals(key, StringComparison.OrdinalIgnoreCase)) return First(k[1]); }
            return null;
        }
        int Quality(List<Pick> l)
        {
            bool none = true;
            foreach (var s in l[0].Is) if (!Unset(S.Get(s[0]))) { none = false; break; }
            if (none) return Math.Min(OwnStep, l.Count - 1);
            for (int i = 0; i < l.Count; i++) if (In(l[i])) return i;
            // A switch that isn't set is what the card's own step makes of it.
            for (int i = 0; i < l.Count; i++)
            {
                bool all = true;
                foreach (var s in l[i].Is) { string v = S.Get(s[0]); if (Unset(v)) v = OfQuality(s[0]) ?? ""; if (!OneOf(v, s[1])) { all = false; break; } }
                if (all) return i;
            }
            return -1;
        }

        // What stands for a value the list of this PC doesn't hold as such: an automatic one shows what it comes to.
        int AtHere(SetRow r)
        {
            string v = S.Get(r.Key).Trim().ToLowerInvariant();
            if (r.Source == "resolutions")
            {
                int lines;
                if (!int.TryParse(v, out lines)) return -1;
                int best = -1;
                for (int i = 0; i < resLines.Count; i++) if (best < 0 || Math.Abs(resLines[i] - lines) < Math.Abs(resLines[best] - lines)) best = i;
                return best;
            }
            if (r.Source == "monitors") { var all = Screens.All(); for (int i = 0; i < all.Count; i++) if (all[i].Main) return i; }      // one that isn't plugged in now
            if (r.Source == "controllers") return A.Devices.Wheel && !WheelOff ? 0 : -1;
            if (r.Source == "rates") { int n; if (int.TryParse(v, out n) && n >= Here().Hz) return Picks(r).Count - 2; }      // the screen's stands before "No limit"
            return -1;
        }
        // The words at the right of a row when none of the list is chosen.
        string Else(SetRow r)
        {
            string v = Now(r.Key);
            return r.Key == "" ? Word("Custom") : Number(v, r);
        }
        // "85 %", "200 nits", "40°", "2x".
        static string Number(string v, SetRow r) { return v + (v == "" || r.Unit == "" ? "" : r.Unit == "°" || r.Unit == "x" ? r.Unit : " " + r.Unit); }

        List<int> resLines = new List<int>();
        // Nothing set is the screen's own size, or what of it this PC keeps up with; a stronger card can draw above it.
        List<Pick> Resolutions(string key)
        {
            var s = Here();
            int lines = Math.Min(s.W, s.H); double shape = Math.Max(s.W, s.H) / (double)Math.Max(1, lines);
            var l = new List<Pick>(); resLines.Clear();
            var steps = new List<int> { 2880, 2160, 1440, 1080, 900, 720, 540, 480, 360, 240 };
            int own; if (!int.TryParse(ByItself(key), out own) || own * 100 >= lines * 99) own = lines;
            foreach (int n in new[] { lines, own }) if (!steps.Contains(n)) steps.Add(n);
            steps.Sort();                                                // right is more, here and in every row of sizes
            foreach (int n in steps)
            {
                resLines.Add(n);
                string num = n.ToString(CultureInfo.InvariantCulture);
                l.Add(new Pick(string.Format(CultureInfo.InvariantCulture, "{0} x {1}", (int)Math.Round(n * shape / 2) * 2, n), new[] { key, n == own ? "" : num })
                    { Is = new[] { new[] { key, (n == own ? "|auto|" : "") + num } } });
            }
            return l;
        }
        List<Pick> Rates(string key)
        {
            int hz = Here().Hz;
            var l = new List<Pick>();
            foreach (int n in new[] { 30, 60, 90, 120, 144, 165, 240 })
                if (n < hz - 1) l.Add(new Pick(n.ToString(CultureInfo.InvariantCulture), new[] { key, n.ToString(CultureInfo.InvariantCulture) }));
            l.Add(new Pick(string.Format(Word("{0} (screen)"), hz), new[] { key, "" }) { Is = new[] { new[] { key, "|display|0|auto|" + hz } } });
            l.Add(new Pick(Word("No limit"), new[] { key, "max" }));
            return l;
        }
        bool WheelOff { get { return OneOf(S.Get("PS3_WHEEL"), "off|0|no|virtual"); } }
        // A setting the file of the connected wheel or controller has a word in counts there (ControlFiles.Says).
        string Now(string key) { return A.Controls.Says(key) ?? S.Get(key); }
        void Put(string key, string v) { if (!A.Controls.Take(key, v)) S.Set(key, v); }
        // What the player drives with. Only with a wheel plugged in is there something to choose.
        List<Pick> Controllers(string key)
        {
            var l = new List<Pick>();
            string pad = A.Devices.PadName; if (pad == "") pad = Word("Keyboard");
            string was = S.Get(key).Trim();                                  // one picked by its number (Wheel > Steering) stays picked
            if (A.Devices.Wheel) l.Add(new Pick(A.Devices.WheelName, new[] { key, was.IndexOf(':') > 0 ? was : "" }) { Is = new[] { new[] { key, "|on|1" } } });
            l.Add(new Pick(pad, new[] { key, "off" }));
            return l;
        }
        // The player's own colour looks (GT5\looks) after the ones that come with the port: a .txt or a .cube file.
        void Looks(List<Pick> l)
        {
            foreach (var p in l) { p.Is = new List<string[]>(p.Is) { new[] { "GT5_LOOK_FILE", "" }, new[] { "GT5_LOOK_LUT", "" } }.ToArray(); p.Sets = new List<string[]>(p.Sets) { new[] { "GT5_LOOK_FILE", "" }, new[] { "GT5_LOOK_LUT", "" } }.ToArray(); }
            string dir = Path.Combine(A.P.Gt5, "looks");
            foreach (string f in Files(dir, "*.txt")) { string n = Path.GetFileNameWithoutExtension(f); l.Add(new Pick(n, new[] { "GT5_LOOK_FILE", n }, new[] { "GT5_LOOK_LUT", "" }) { Is = new[] { new[] { "GT5_LOOK_FILE", n } } }); }
            foreach (string f in Files(dir, "*.cube")) { string n = Path.GetFileName(f); l.Add(new Pick(Path.GetFileNameWithoutExtension(f), new[] { "GT5_LOOK_LUT", n }, new[] { "GT5_LOOK_FILE", "" }) { Is = new[] { new[] { "GT5_LOOK_LUT", n }, new[] { "GT5_LOOK_FILE", "" } } }); }
        }
        // The player's own HUDs (GT5\hud). The game's rule for a name: letters, digits, blanks, - _ and . (not first), and not one of its own.
        void Huds(List<Pick> l, string key)
        {
            foreach (string f in Files(Path.Combine(A.P.Gt5, "hud"), "*.txt"))
            {
                string id = Path.GetFileNameWithoutExtension(f);
                if (id.Length == 0 || id.Length > 40 || id[0] == '.' || !Regex.IsMatch(id, "^[A-Za-z0-9 _.-]+$")) continue;
                bool own = false;
                foreach (var r in SettingsTable.Rows) if (r.Key == key) foreach (var c in r.Choices) if (OneOf(id, c.Value)) own = true;
                if (!own) l.Add(new Pick(id, new[] { key, id }));
            }
        }
        static string[] Files(string dir, string what)
        {
            try { if (!Directory.Exists(dir)) return new string[0]; var f = Directory.GetFiles(dir, what); Array.Sort(f, StringComparer.OrdinalIgnoreCase); return f; } catch { return new string[0]; }
        }
        List<Pick> Monitors(string key)
        {
            var l = new List<Pick>();
            foreach (var s in Screens.All()) l.Add(new Pick(string.Format(CultureInfo.InvariantCulture, "{0}: {1} x {2}, {3} {4}", s.N, s.W, s.H, s.Hz, T.Get("unit.hz")), new[] { key, s.Main ? "" : s.N.ToString(CultureInfo.InvariantCulture) }) { Is = new[] { new[] { key, (s.Main ? "|" : "") + s.N } } });
            return l;
        }
        // The game's languages, in their own words. This launcher and the game's menu follow it where they have it (T.Pick).
        public static readonly string[][] Tongues =
        {
            new[] { "en", "English (US)" }, new[] { "en-gb", "English (UK)" }, new[] { "fr", "Français" }, new[] { "es", "Español" }, new[] { "de", "Deutsch" }, new[] { "it", "Italiano" },
            new[] { "nl", "Nederlands" }, new[] { "pt", "Português" }, new[] { "pt-br", "Português (Brasil)" }, new[] { "ru", "Русский" }, new[] { "pl", "Polski" }, new[] { "tr", "Türkçe" },
            new[] { "fi", "Suomi" }, new[] { "sv", "Svenska" }, new[] { "da", "Dansk" }, new[] { "no", "Norsk" }, new[] { "ja", "日本語" }, new[] { "ko", "한국어" },
            new[] { "zh-t", "中文（繁體）" }, new[] { "zh-s", "中文（简体）" }
        };
        List<Pick> Languages(string key)
        {
            var l = new List<Pick>();
            string win = "";
            foreach (var t in Tongues) if (win == "" && t[0] == T.WindowsGame()) win = t[1];
            // Windows' own language first: nothing written, so it goes on following Windows.
            // Both menus follow the game's language: a menu's own, from an older version, goes with the first choice.
            Func<string, string, Pick> one = delegate (string name, string code) { return new Pick(name, new[] { key, code }, new[] { "GT5_MENU_LANG", "" }, new[] { "GT5_LAUNCHER_LANG", "" }) { Is = new[] { new[] { key, code } } }; };
            l.Add(one(win == "" ? "English (US)" : win, ""));
            foreach (var t in Tongues) if (t[1] != l[0].Name) l.Add(one(t[1], t[0]));
            return l;
        }

        // On or off from somewhere else. on1: what on is, for a setting of more than two values.
        public void Turn(SetRow r, bool on, string on1)
        {
            Put(r.Key, r.Key == Scenery && on == ByShadows() ? "" : on1 != null ? (on ? on1 : "") : First(on ? r.On : r.Off)); A.Saved(r.Key);
        }

        // -- the control at the right --
        // done: called after each change.
        public Value Make(SetRow r, Action done)
        {
            if (r.Kind == "bool")
            {
                var sw = new OnOff(IsOn(r), Word("On"), Word("Off"));
                sw.S.Changed += delegate (bool on) { Put(r.Key, r.Key == Scenery && on == ByShadows() ? "" : First(on ? r.On : r.Off)); A.Saved(r.Key); done(); };
                if (r.Opens != null && IsOn(r)) return new WithBtn(sw, new Btn(T.Of(r.Opens), Look2.Plain, delegate { A.OpenPart(r.Id); }));
                return sw;
            }
            if (r.Kind == "number")
            {
                double at;
                if (!double.TryParse(Now(r.Key), NumberStyles.Float, CultureInfo.InvariantCulture, out at)) at = r.Shown;
                var sl = new Slide(r.Min, r.Max, r.Step, at, delegate (double v) { return Number(v.ToString("0.##", CultureInfo.CurrentCulture), r); });
                sl.Changed += delegate (double v) { Put(r.Key, Math.Abs(v - r.Shown) < r.Step / 100 ? "" : v.ToString("0.###", CultureInfo.InvariantCulture)); A.SaveSoon(); done(); };
                return sl;
            }
            if (r.Kind == "text")
            {
                var f = new Field(S.Get(r.Key), r.Hint, (int)r.Max);
                f.Done += delegate (string v) { S.Set(r.Key, v.Trim().Replace("\"", "")); A.Saved(r.Key); done(); };
                return new FieldValue(f, Ui.Col);
            }
            if (r.Kind == "action") return new Buttons(new Btn(T.Get("b.open"), Look2.Plain, delegate { A.OpenPart(r.Id); }) { Width = Ui.Col + 3, Margin = new System.Windows.Thickness(-1.5, 0, -1.5, 0) });
            var l = Picks(r);
            if (l.Count == 1) return new Fact(l[0].Name);
            int now = At(r, l);
            var names = new List<string>();
            foreach (var p in l) names.Add(p.Name);
            bool small = r.Source != "controllers" && Segments.Fit(names);
            Action<int, Action<int>> choose = delegate (int i, Action<int> back) { Choose(r, l[i], done, delegate { back(At(r, l)); }); };
            if (small)
            {
                var sg = new Segments(names.ToArray(), now);
                sg.Changed += delegate (int i) { choose(i, delegate (int was) { sg.Chosen = was; }); };
                return sg;
            }
            var d = new Drop(names.ToArray(), now, now < 0 ? Else(r) : "");
            d.Changed += delegate (int i) { choose(i, delegate (int was) { d.Chosen = was; }); };
            return d;
        }
        // The scenery's shadows come with Ultra shadows when nobody chose (gt5_envshadow.cpp).
        const string Scenery = "PS3_TRACK_SHADOWS";
        bool ByShadows() { string v = S.Get("LD_SHADOWS"); return OneOf(Unset(v) ? ByItself("LD_SHADOWS") : v, "ultra|4"); }
        public bool IsOn(SetRow r)
        {
            string v = Now(r.Key).Trim();
            if (r.Key == Scenery && Unset(v)) return ByShadows();
            if (OneOf(v, r.On)) return true;
            if (OneOf(v, r.Off)) return false;
            return v != "" && v != "0" && !v.Equals("off", StringComparison.OrdinalIgnoreCase) && !v.Equals("no", StringComparison.OrdinalIgnoreCase);
        }

        // Upscaling and anti-aliasing are one switch of the game's: an upscaler puts the player's anti-aliasing aside (LD_AA_PLAIN), Off
        // brings it back.
        static bool Upscaler(string v) { v = (v ?? "").Trim().ToLowerInvariant(); return v.StartsWith("dl") || v.StartsWith("fsr") || v.StartsWith("xess"); }
        void Upscaling(string to)
        {
            string now = S.Get("LD_AA").Trim(), kept = S.Get("LD_AA_PLAIN").Trim();
            if (Upscaler(to)) { if (!Upscaler(now)) S.Set("LD_AA_PLAIN", now); S.Set("LD_AA", to); }
            else if (Upscaler(now)) { S.Set("LD_AA", Upscaler(kept) ? "" : kept); S.Set("LD_AA_PLAIN", ""); }
        }

        // A value picked. One that needs NVIDIA's, AMD's or Intel's files gets them first (back: it didn't come to it).
        void Choose(SetRow r, Pick p, Action done, Action back)
        {
            Action write = delegate
            {
                // The step the card has by itself: nothing set, so it goes on having it.
                bool own = r.Source == "quality" && Picks(r)[Math.Min(OwnStep, r.Choices.Length - 1)].Name == p.Name;
                if (r.Id == "upscaling") Upscaling(p.Sets[0][1]);
                else foreach (var s in p.Sets) Put(s[0], own ? "" : s[1]);
                // An older launcher switched the grip off for good once ghosts were shared.
                if (r.Id == "grip" && S.Get("GT5_GHOSTS") != "") S.Set("GT5_GHOSTS", "");
                // The same for one part of it: what the card has there by itself isn't written.
                if (r.Key != "" && p.Sets.Length == 1 && ByItself(r.Key) == p.Sets[0][1]) S.Set(r.Key, "");
                string first = p.Sets.Length > 0 ? p.Sets[0][0] : r.Key;
                A.Saved(first);
                done();
            };
            if (r.Key == "GT5_LAUNCHER_PICTURE" && p.Sets[0][1] == "own" && !PagePlay.TakeOwn(A)) { back(); return; }
            Addon need = null;
            foreach (var s in p.Sets) need = need ?? A.Parts.For(s[0], s[1]);
            if (need == null) write(); else A.Parts.Get(need, write, back);
        }

        // Not as it comes: the round arrow in its row.
        public bool Changed(SetRow r)
        {
            if (r.Kind == "action" || r.Kind == "text" || (r.Source == "controllers" && !A.Devices.Wheel)) return false;
            if (r.Kind == "choice")
            {
                var l = Picks(r); int at = At(r, l);
                if (r.Source == "quality") return at != Math.Min(OwnStep, l.Count - 1);
                if (at >= 0) { foreach (var s in l[at].Is) if (!OneOf(Settings.Default(s[0]), s[1])) return true; return false; }
            }
            return !Now(r.Key).Trim().Equals(Settings.Default(r.Key), StringComparison.OrdinalIgnoreCase);
        }
        // Back to how it comes: every switch any of its values sets is no longer set.
        public void Undo(SetRow r)
        {
            var keys = new List<string>();
            if (r.Key != "") keys.Add(r.Key);
            if (r.Kind == "choice") foreach (var p in Picks(r)) foreach (var s in p.Sets) if (!keys.Contains(s[0])) keys.Add(s[0]);
            if (r.Id == "upscaling") Upscaling("");
            else foreach (string k in keys) { A.Controls.Take(k, ""); S.Set(k, Settings.Default(k)); }
            if (keys.Count > 0) A.Saved(keys[0]);
        }
    }
}
