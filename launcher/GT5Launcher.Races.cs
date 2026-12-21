// GT5 Launcher: the Race maker and Seasonal Events windows (Mods page). Built with GT5Launcher.cs (build-launcher.ps1
// takes every GT5Launcher.*.cs beside it). The work is done by GT5\scripts\race_maker.py and seasonal.py (--json);
// these windows only gather the choices and show what the scripts say. Texts: class T, keys "rm." and "sea.".
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;
using System.Windows.Forms;

namespace Gt5Launcher
{
    // One entry of a list or a drop-down: the words shown and what is behind them.
    class RaceItem
    {
        public string Text; public string Key; public Dictionary<string, object> D;
        public RaceItem(string text, string key, Dictionary<string, object> d) { Text = text; Key = key; D = d; }
        public override string ToString() { return Text; }
    }

    static class RaceUi
    {
        public static string Maker(Paths p) { return Path.Combine(p.Gt5, "scripts", "race_maker.py"); }
        public static string Seasonal(Paths p) { return Path.Combine(p.Gt5, "scripts", "seasonal.py"); }
        public static Label Dim(string text, int x, int y, int w)
        {
            return new Label { Text = text, ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                               MaximumSize = new Size(w, 0), AutoSize = true };
        }
        public static ComboBox Combo(int x, int y, int w)
        {
            return new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, FlatStyle = FlatStyle.Flat, BackColor = Look.Panel,
                                  ForeColor = Look.Text, Location = new Point(x, y), Width = w };
        }
        public static NumericUpDown Num(int x, int y, int w, int lo, int hi, int value, int step)
        {
            return new NumericUpDown { Location = new Point(x, y), Width = w, Minimum = lo, Maximum = hi, Value = value, Increment = step,
                                       ThousandsSeparator = hi > 9999, BackColor = Look.Panel, ForeColor = Look.Text };
        }
        public static FlatButton Button(string text, int x, int y, int w, bool main)
        {
            return main ? new FlatButton(text, Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(x, y), Size = new Size(w, 32) }
                        : new FlatButton(text, Look.Panel, Look.NavHot) { Location = new Point(x, y), Size = new Size(w, 32) };
        }
        public static int Int(Dictionary<string, object> d, string k, int def)
        {
            object o;
            if (d == null || !d.TryGetValue(k, out o) || o == null || o is bool) return def;
            try { return Convert.ToInt32(o, CultureInfo.InvariantCulture); } catch { return def; }
        }
        public static List<string> Strings(Dictionary<string, object> d, string k)
        {
            var list = new List<string>();
            object o;
            if (d != null && d.TryGetValue(k, out o) && o is IEnumerable && !(o is string))
                foreach (object x in (IEnumerable)o) if (x != null) list.Add(Convert.ToString(x, CultureInfo.InvariantCulture));
            return list;
        }
        public static Dictionary<string, object> Sub(Dictionary<string, object> d, string k)
        {
            object o;
            return d != null && d.TryGetValue(k, out o) ? o as Dictionary<string, object> : null;
        }
        public static string LapText(int ms)
        {
            if (ms <= 0) return "";
            return string.Format(CultureInfo.InvariantCulture, "{0}:{1:00.000}", ms / 60000, (ms % 60000) / 1000.0);
        }
        public static string Credits(int n) { return n.ToString("N0", CultureInfo.InvariantCulture); }
        // The race mods a script's answer names (put in: "mod", "where"[].mod; taken out: "removed"), so the Mods page's
        // switch of each can be cleared (LauncherForm.OpenRaceWindow).
        public static void NoteMods(List<string> into, Dictionary<string, object> r)
        {
            var names = new List<string> { ModTools.Str(r, "mod") };
            object o;
            if (r != null && r.TryGetValue("removed", out o)) { if (o is string) names.Add((string)o); else names.AddRange(Strings(r, "removed")); }
            foreach (var w in ModTools.Rows(r, "where")) names.Add(ModTools.Str(w, "mod"));
            foreach (string n in names) if (n.StartsWith("race-", StringComparison.Ordinal) && !into.Contains(n)) into.Add(n);
        }
        public static void Dark(Form f)
        {
            f.StartPosition = FormStartPosition.CenterParent;
            f.FormBorderStyle = FormBorderStyle.FixedSingle; f.MaximizeBox = false; f.MinimizeBox = false; f.ShowInTaskbar = false;
            f.BackColor = Look.Bg; f.ForeColor = Look.Text; f.Font = Look.F(10f, FontStyle.Regular);
            try { f.Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
        }
        // The launcher's --screenshot: a window off-screen, never in front (ShowWithoutActivation), as a PNG.
        public static void Shot(Form f, string file)
        {
            f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
            f.Show();
            Application.DoEvents();
            using (var bmp = new Bitmap(f.Width, f.Height))
            {
                f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                bmp.Save(file, System.Drawing.Imaging.ImageFormat.Png);
            }
            f.Close();
        }
    }

    // ---- Race maker -------------------------------------------------------------------------------------------------
    // A race of your own (race_maker.py): put in place of one A-Spec event (a mod with a files folder), or with the
    // Master Mod as a new My Game event; shared as a GT5R- code or a .gt5race file.
    class RaceMakerForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        protected override bool ShowWithoutActivation { get { return Program.Screenshot; } }
        readonly Paths P;
        readonly TextBox name, cars;
        readonly ComboBox track, weather, time, start, grid, tyres, drive, place;
        readonly CheckBox reverse;
        readonly NumericUpDown laps, prize, count, power, pp;
        readonly ListBox raceList;
        readonly FlatButton install, mygame;
        readonly Label state;
        readonly List<Dictionary<string, object>> races = new List<Dictionary<string, object>>();
        List<Dictionary<string, object>> trackRows = new List<Dictionary<string, object>>(), placeRows = new List<Dictionary<string, object>>(),
                                         carRows = new List<Dictionary<string, object>>();
        // What a loaded race had that this window has no box for (other rules and options): kept as it was.
        Dictionary<string, object> keepRules = new Dictionary<string, object>(), keepOptions = new Dictionary<string, object>();
        string note = "", author = "";
        int skill = 100;
        bool masterMod, busy;
        public bool Ready, Changed;
        public readonly List<string> Mods = new List<string>();   // race mods put in or taken out here

        static readonly string[] Tyres = { "", "comfort_hard", "comfort_medium", "comfort_soft", "sports_hard", "sports_medium", "sports_soft",
                                           "sports_super_soft", "racing_hard", "racing_medium", "racing_soft", "racing_super_soft" };
        static readonly string[] TyreNames = { "", "Comfort Hard", "Comfort Medium", "Comfort Soft", "Sports Hard", "Sports Medium", "Sports Soft",
                                               "Sports Super Soft", "Racing Hard", "Racing Medium", "Racing Soft", "Racing Super Soft" };

        public RaceMakerForm(Paths p)
        {
            P = p;
            Text = T.Get("rm.title");
            ClientSize = new Size(780, 700);
            RaceUi.Dark(this);
            int x = 20, y = 14, c2 = 150;
            Controls.Add(new Label { Text = T.Get("rm.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 38;
            var intro = RaceUi.Dim(T.Get("rm.intro"), x, y, 740);
            Controls.Add(intro);
            y += intro.PreferredHeight + 10;

            Controls.Add(new Label { Text = T.Get("rm.name"), AutoSize = true, Location = new Point(x, y + 3) });
            name = new TextBox { Location = new Point(c2, y), Width = 300, MaxLength = 40, BackColor = Look.Panel, ForeColor = Look.Text,
                                 BorderStyle = BorderStyle.FixedSingle, Text = "My race" };
            Controls.Add(name);
            y += 36;

            // one race: track, reverse, laps, weather, time, start, prize; "Add this race" puts it in the list
            Controls.Add(new Label { Text = T.Get("rm.track"), AutoSize = true, Location = new Point(x, y + 3) });
            track = RaceUi.Combo(c2, y, 300);
            track.SelectedIndexChanged += delegate { TrackChanged(); };
            Controls.Add(track);
            reverse = new CheckBox { Text = T.Get("rm.reverse"), AutoSize = true, Location = new Point(c2 + 312, y + 2), ForeColor = Look.Text };
            Controls.Add(reverse);
            Controls.Add(new Label { Text = T.Get("rm.laps"), AutoSize = true, Location = new Point(c2 + 420, y + 3) });
            laps = RaceUi.Num(c2 + 500, y, 70, 1, 200, 5, 1);
            Controls.Add(laps);
            y += 34;
            Controls.Add(new Label { Text = T.Get("rm.weather"), AutoSize = true, Location = new Point(x, y + 3) });
            weather = RaceUi.Combo(c2, y, 300);
            foreach (string w in new[] { "dry", "changing", "rain" }) weather.Items.Add(new RaceItem(T.Get("rm.w." + w), w, null));
            weather.SelectedIndex = 0;
            Controls.Add(weather);
            Controls.Add(new Label { Text = T.Get("rm.time"), AutoSize = true, Location = new Point(c2 + 312, y + 3) });
            time = RaceUi.Combo(c2 + 420, y, 80);
            for (int h = 0; h < 24; h++) time.Items.Add(new RaceItem(h + ":00", h + ":00", null));
            time.SelectedIndex = 12;
            Controls.Add(time);
            y += 34;
            Controls.Add(new Label { Text = T.Get("rm.start"), AutoSize = true, Location = new Point(x, y + 3) });
            start = RaceUi.Combo(c2, y, 140);
            foreach (string s in new[] { "grid", "rolling" }) start.Items.Add(new RaceItem(T.Get("rm.s." + s), s, null));
            start.SelectedIndex = 0;
            Controls.Add(start);
            Controls.Add(new Label { Text = T.Get("rm.prize"), AutoSize = true, Location = new Point(c2 + 160, y + 3) });
            prize = RaceUi.Num(c2 + 290, y, 110, 0, 5000000, 50000, 1000);
            Controls.Add(prize);
            var add = RaceUi.Button(T.Get("rm.add"), c2 + 420, y - 2, 190, true);
            add.Click += delegate { AddRace(); };
            Controls.Add(add);
            y += 38;
            Controls.Add(new Label { Text = T.Get("rm.races"), AutoSize = true, Location = new Point(x, y + 3) });
            raceList = new ListBox { Location = new Point(c2, y), Size = new Size(460, 84), BackColor = Look.Panel, ForeColor = Look.Text,
                                     BorderStyle = BorderStyle.FixedSingle };
            Controls.Add(raceList);
            var del = RaceUi.Button(T.Get("rm.remove"), c2 + 470, y, 140, false);
            del.Click += delegate { if (raceList.SelectedIndex >= 0) { races.RemoveAt(raceList.SelectedIndex); ShowRaces(); } };
            Controls.Add(del);
            y += 94;

            // the opponents
            Controls.Add(new Label { Text = T.Get("rm.cars"), AutoSize = true, Location = new Point(x, y + 3), MaximumSize = new Size(125, 0) });
            cars = new TextBox { Location = new Point(c2, y), Size = new Size(460, 56), Multiline = true, ScrollBars = ScrollBars.Vertical,
                                 BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle };
            Controls.Add(cars);
            var pick = RaceUi.Button(T.Get("rm.pick"), c2 + 470, y, 140, false);
            pick.Click += delegate { PickCars(); };
            Controls.Add(pick);
            y += 64;
            Controls.Add(new Label { Text = T.Get("rm.count"), AutoSize = true, Location = new Point(x, y + 3) });
            count = RaceUi.Num(c2, y, 60, 2, 16, 12, 1);
            Controls.Add(count);
            Controls.Add(new Label { Text = T.Get("rm.grid"), AutoSize = true, Location = new Point(c2 + 80, y + 3) });
            grid = RaceUi.Combo(c2 + 190, y, 160);
            foreach (string g in new[] { "back", "middle", "front" }) grid.Items.Add(new RaceItem(T.Get("rm.g." + g), g, null));
            grid.SelectedIndex = 0;
            Controls.Add(grid);
            y += 36;

            // your car's rules
            Controls.Add(new Label { Text = T.Get("rm.maxpower"), AutoSize = true, Location = new Point(x, y + 3) });
            power = RaceUi.Num(c2, y, 80, 0, 2000, 0, 10);
            Controls.Add(power);
            Controls.Add(new Label { Text = T.Get("rm.maxpp"), AutoSize = true, Location = new Point(c2 + 100, y + 3) });
            pp = RaceUi.Num(c2 + 230, y, 70, 0, 1000, 0, 5);
            Controls.Add(pp);
            Controls.Add(new Label { Text = T.Get("rm.tyres"), AutoSize = true, Location = new Point(c2 + 320, y + 3) });
            tyres = RaceUi.Combo(c2 + 440, y, 170);
            for (int i = 0; i < Tyres.Length; i++) tyres.Items.Add(new RaceItem(i == 0 ? T.Get("rm.any") : TyreNames[i], Tyres[i], null));
            tyres.SelectedIndex = 0;
            Controls.Add(tyres);
            y += 34;
            Controls.Add(new Label { Text = T.Get("rm.drive"), AutoSize = true, Location = new Point(x, y + 3) });
            drive = RaceUi.Combo(c2, y, 80);
            foreach (string d in new[] { "", "FR", "FF", "4WD", "MR" }) drive.Items.Add(new RaceItem(d == "" ? T.Get("rm.any") : d, d, null));
            drive.SelectedIndex = 0;
            Controls.Add(drive);
            Controls.Add(RaceUi.Dim(T.Get("rm.rules.help"), c2 + 100, y + 4, 520));
            y += 40;

            // where it goes, and sharing
            Controls.Add(new Label { Text = T.Get("rm.place"), AutoSize = true, Location = new Point(x, y + 3) });
            place = RaceUi.Combo(c2, y, 460);
            Controls.Add(place);
            y += 36;
            install = RaceUi.Button(T.Get("rm.install"), c2, y, 200, true);
            install.Click += delegate { Install(); };
            Controls.Add(install);
            mygame = RaceUi.Button(T.Get("rm.mygame"), c2 + 210, y, 200, true);
            mygame.Click += delegate { MyGame(); };
            mygame.Visible = false;
            Controls.Add(mygame);
            // takes the race of this name out again: its mod, or its My Game files (race_maker.py remove)
            var takeOut = RaceUi.Button(T.Get("sea.remove"), c2 + 420, y, 190, false);
            takeOut.Click += delegate { TakeOut(); };
            Controls.Add(takeOut);
            y += 42;
            var code = RaceUi.Button(T.Get("rm.code"), x, y, 170, false);
            code.Click += delegate { CopyCode(); };
            var paste = RaceUi.Button(T.Get("rm.paste"), x + 180, y, 170, false);
            paste.Click += delegate { PasteCode(); };
            var save = RaceUi.Button(T.Get("rm.save"), x + 360, y, 170, false);
            save.Click += delegate { SaveFile(); };
            var load = RaceUi.Button(T.Get("rm.load"), x + 540, y, 170, false);
            load.Click += delegate { LoadFile(); };
            Controls.Add(code); Controls.Add(paste); Controls.Add(save); Controls.Add(load);
            y += 44;
            state = new Label { ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, y),
                                Size = new Size(600, ClientSize.Height - y - 8) };
            Controls.Add(state);
            var close = RaceUi.Button(T.Get("uw.close"), 640, ClientSize.Height - 46, 120, false);
            close.Click += delegate { Close(); };
            Controls.Add(close);
            Shown += delegate
            {
                try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { }
                if (!Program.Screenshot) ReadGame();
            };
        }

        void Say(string text) { state.Text = text; }

        // The tracks, cars and places of this install (three calls of race_maker.py, one after the other).
        void ReadGame()
        {
            if (!ModTools.Ready(P, RaceUi.Maker(P))) { Say(T.Get("fail.update")); return; }
            Say(T.Get("rm.wait"));
            ModTools.Run(this, P, new List<string> { RaceUi.Maker(P), "tracks", "--json" }, delegate (int c1, string o1, string e1)
            {
                var r = ModTools.Json(o1);
                if (r != null) trackRows = ModTools.Rows(r, "tracks");
                FillTracks();
                ModTools.Run(this, P, new List<string> { RaceUi.Maker(P), "places", "--json" }, delegate (int c2, string o2, string e2)
                {
                    var q = ModTools.Json(o2);
                    if (q != null) { placeRows = ModTools.Rows(q, "places"); masterMod = ModTools.True(q, "master_mod"); }
                    mygame.Visible = masterMod;
                    FillPlaces();
                    ModTools.Run(this, P, new List<string> { RaceUi.Maker(P), "cars", "--json" }, delegate (int c3, string o3, string e3)
                    {
                        var cr = ModTools.Json(o3);
                        if (cr != null) carRows = ModTools.Rows(cr, "cars");
                        Ready = true;
                        Say(c1 == 0 && c2 == 0 ? "" : string.Format(T.Get("rm.fail"), ModTools.LastLine(o1 + o2, e1 + e2)));
                    });
                });
            });
        }

        void FillTracks()
        {
            track.Items.Clear();
            foreach (var t in trackRows)
                track.Items.Add(new RaceItem(ModTools.Str(t, "name"), ModTools.Str(t, "label"), t));
            if (track.Items.Count > 0) track.SelectedIndex = 0;
        }

        Dictionary<string, object> TrackOf(string label)
        {
            foreach (var t in trackRows) if (ModTools.Str(t, "label") == label) return t;
            return null;
        }

        void TrackChanged()
        {
            var it = track.SelectedItem as RaceItem;
            var t = it != null ? it.D : null;
            reverse.Enabled = t != null && ModTools.True(t, "reverse");
            if (!reverse.Enabled) reverse.Checked = false;
            weather.Enabled = t != null && ModTools.True(t, "rain");
            if (!weather.Enabled) weather.SelectedIndex = 0;
            time.Enabled = t != null && ModTools.True(t, "night");
            if (!time.Enabled) time.SelectedIndex = 12;
            if (t != null) count.Maximum = Math.Max(2, Math.Min(16, RaceUi.Int(t, "grid", 12)));
        }

        string RaceText(Dictionary<string, object> r)
        {
            var t = TrackOf(ModTools.Str(r, "track"));
            string n = t != null ? ModTools.Str(t, "name") : ModTools.Str(r, "track");
            if (ModTools.True(r, "reverse")) n += " (" + T.Get("rm.reverse").ToLowerInvariant() + ")";
            int lp = RaceUi.Int(r, "laps", 0), mn = RaceUi.Int(r, "minutes", 0);
            string len = lp > 0 ? string.Format(T.Get("rm.nlaps"), lp) : string.Format(T.Get("rm.nmin"), mn);
            var pz = RaceUi.Strings(r, "prize");
            string money = pz.Count > 0 ? RaceUi.Credits(int.Parse(pz[0], CultureInfo.InvariantCulture)) + " Cr." : "";
            string w = ModTools.Str(r, "weather");
            return n + ", " + len + (w != "" && w != "dry" ? ", " + T.Get("rm.w." + w) : "") + (money != "" ? ", 1st " + money : "");
        }

        void ShowRaces()
        {
            raceList.Items.Clear();
            for (int i = 0; i < races.Count; i++) raceList.Items.Add((i + 1) + ". " + RaceText(races[i]));
            FillPlaces();
        }

        void AddRace()
        {
            var it = track.SelectedItem as RaceItem;
            if (it == null) return;
            if (races.Count >= 6) { Say(T.Get("rm.six")); return; }
            var r = new Dictionary<string, object> {
                { "track", it.Key }, { "reverse", reverse.Checked }, { "laps", (int)laps.Value },
                { "weather", ((RaceItem)weather.SelectedItem).Key }, { "time", ((RaceItem)time.SelectedItem).Key },
                { "start", ((RaceItem)start.SelectedItem).Key }, { "prize", new List<int> { (int)prize.Value } } };
            races.Add(r);
            ShowRaces();
            Say("");
        }

        void FillPlaces()
        {
            object was = place.SelectedItem;
            string key = was is RaceItem ? ((RaceItem)was).Key : "";
            place.Items.Clear();
            foreach (var p in placeRows)
            {
                if (RaceUi.Int(p, "races", 0) != races.Count) continue;
                string taken = ModTools.Str(p, "taken_by");
                var names = new List<string>();
                foreach (string lab in RaceUi.Strings(p, "tracks"))
                {
                    var t = TrackOf(lab.StartsWith("r_") ? lab.Substring(2) : lab);
                    names.Add((t != null ? ModTools.Str(t, "name") : lab) + (lab.StartsWith("r_") ? " (" + T.Get("rm.reverse").ToLowerInvariant() + ")" : ""));
                }
                string text = string.Format(T.Get("rm.placeline"), RaceUi.Int(p, "place", 0), RaceUi.Int(p, "level", 0), string.Join(", ", names.ToArray()));
                if (ModTools.True(p, "championship")) text += " (" + T.Get("rm.champ") + ")";
                if (taken != "") text += " [" + taken + "]";
                place.Items.Add(new RaceItem(text, Convert.ToString(RaceUi.Int(p, "place", 0), CultureInfo.InvariantCulture), p));
            }
            for (int i = 0; i < place.Items.Count; i++) if (((RaceItem)place.Items[i]).Key == key) place.SelectedIndex = i;
            if (place.SelectedIndex < 0 && place.Items.Count > 0) place.SelectedIndex = 0;
            install.Enabled = place.Items.Count > 0 && races.Count > 0;
        }

        // Opponents by the power limit (mods\car_specs.txt has the figures): the 16 nearest under it, of the drive asked.
        void PickCars()
        {
            int most = (int)power.Value;
            string dr = ((RaceItem)drive.SelectedItem).Key;
            var pickList = new List<KeyValuePair<int, string>>();
            foreach (var c in carRows)
            {
                int pw = RaceUi.Int(c, "power", 0);
                if (pw <= 0 || (most > 0 && pw > most) || (dr != "" && ModTools.Str(c, "drive") != dr)) continue;
                pickList.Add(new KeyValuePair<int, string>(pw, ModTools.Str(c, "label")));
            }
            if (pickList.Count == 0) { Say(T.Get(carRows.Count == 0 ? "rm.nocars" : "rm.nopick")); return; }
            pickList.Sort(delegate (KeyValuePair<int, string> a, KeyValuePair<int, string> b) { return b.Key != a.Key ? b.Key.CompareTo(a.Key) : string.CompareOrdinal(a.Value, b.Value); });
            var labels = new List<string>();
            for (int i = 0; i < pickList.Count && i < 16; i++) labels.Add(pickList[i].Value);
            cars.Text = string.Join(" ", labels.ToArray());
        }

        // The race as race_maker.py reads it (a .gt5race file's JSON).
        Dictionary<string, object> Description()
        {
            var labels = new List<string>(cars.Text.Split(new[] { ' ', '\t', '\r', '\n', ',' }, StringSplitOptions.RemoveEmptyEntries));
            var rules = new Dictionary<string, object>(keepRules);
            rules["max_power"] = (int)power.Value; rules["max_pp"] = (int)pp.Value;
            rules["tyres"] = ((RaceItem)tyres.SelectedItem).Key; rules["drive"] = ((RaceItem)drive.SelectedItem).Key;
            return new Dictionary<string, object> {
                { "format", "gt5-race" }, { "version", 1 }, { "name", name.Text.Trim() }, { "author", author }, { "note", note },
                { "races", races },
                { "field", new Dictionary<string, object> { { "cars", labels }, { "count", (int)count.Value },
                                                            { "skill", skill }, { "grid", ((RaceItem)grid.SelectedItem).Key } } },
                { "rules", rules }, { "options", keepOptions } };
        }

        // The description in a file for the script (the launcher's own folder for such files: .gt5\races).
        string WriteTemp()
        {
            string dir = Path.Combine(P.Root, ".gt5", "races");
            Directory.CreateDirectory(dir);
            string f = Path.Combine(dir, "last.gt5race");
            File.WriteAllText(f, new JavaScriptSerializer().Serialize(Description()), new UTF8Encoding(false));
            return f;
        }

        void Tool(List<string> args, Action<Dictionary<string, object>> ok) { Tool(args, ok, null); }
        // no: takes an answer that says no; false = shown as any other failure.
        void Tool(List<string> args, Action<Dictionary<string, object>> ok, Func<Dictionary<string, object>, bool> no)
        {
            if (busy) return;
            if (!ModTools.Ready(P, RaceUi.Maker(P))) { Say(T.Get("fail.update")); return; }
            busy = true;
            Say(T.Get("rm.working"));
            ModTools.Run(this, P, args, delegate (int code, string o, string e)
            {
                busy = false;
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok"))
                {
                    if (no != null && no(r)) return;
                    string why = ModTools.Str(r, "why");
                    Say(why == "game" ? T.Get("fail.game") : string.Format(T.Get("rm.fail"), r != null ? ModTools.Str(r, "text") : ModTools.LastLine(o, e)));
                    return;
                }
                ok(r);
            });
        }

        string Notes(Dictionary<string, object> r) { return string.Join("\n", RaceUi.Strings(r, "notes").ToArray()); }

        string mine = "";   // the race this window put in: put in again under the same name it is an edit, no question
        void Install() { Install(name.Text.Trim() == mine && mine != ""); }
        void Install(bool over)
        {
            if (races.Count == 0) { Say(T.Get("rm.noraces")); return; }
            var it = place.SelectedItem as RaceItem;
            if (it == null) return;
            string called = name.Text.Trim();
            var args = new List<string> { RaceUi.Maker(P), "install", WriteTemp(), "--place", it.Key, "--json" };
            if (over) args.Add("--replace");
            Tool(args, delegate (Dictionary<string, object> r)
            {
                mine = called;
                Changed = true;
                RaceUi.NoteMods(Mods, r);
                Say(string.Format(T.Get("rm.installed"), ModTools.Str(r, "mod"), ModTools.Str(r, "place")) + "\n" + Notes(r));
            }, delegate (Dictionary<string, object> r)
            {
                if (over || ModTools.Str(r, "why") != "exists") return false;
                if (MessageBox.Show(this, string.Format(T.Get("rm.over"), called), T.Get("rm.title"), MessageBoxButtons.YesNo, MessageBoxIcon.None,
                                    MessageBoxDefaultButton.Button2) == DialogResult.Yes) Install(true);
                else Say(T.Get("rm.over.no"));
                return true;
            });
        }

        void MyGame()
        {
            if (races.Count == 0) { Say(T.Get("rm.noraces")); return; }
            Tool(new List<string> { RaceUi.Maker(P), "mygame", WriteTemp(), "--json" }, delegate (Dictionary<string, object> r)
            {
                Changed = true;
                Say(string.Format(T.Get("rm.added"), string.Join(", ", RaceUi.Strings(r, "files").ToArray())) + "\n" + Notes(r));
            });
        }

        void TakeOut()
        {
            if (name.Text.Trim() == "") return;
            Tool(new List<string> { RaceUi.Maker(P), "remove", name.Text.Trim(), "--json" }, delegate (Dictionary<string, object> r)
            {
                Changed = true;
                RaceUi.NoteMods(Mods, r);
                Say(T.Get("sea.done.remove"));
            });
        }

        void CopyCode()
        {
            if (races.Count == 0) { Say(T.Get("rm.noraces")); return; }
            Tool(new List<string> { RaceUi.Maker(P), "code", WriteTemp(), "--json" }, delegate (Dictionary<string, object> r)
            {
                try { Clipboard.SetText(ModTools.Str(r, "code")); Say(T.Get("rm.copied")); }
                catch { Say(ModTools.Str(r, "code")); }
            });
        }

        void PasteCode()
        {
            string text = "";
            try { text = Clipboard.GetText().Trim(); } catch { }
            if (!text.ToUpperInvariant().StartsWith("GT5R-")) { Say(T.Get("rm.nocode")); return; }
            Tool(new List<string> { RaceUi.Maker(P), "open", text, "--json" }, delegate (Dictionary<string, object> r) { Fill(RaceUi.Sub(r, "race")); });
        }

        void LoadFile()
        {
            using (var d = new OpenFileDialog { Filter = T.Get("rm.filter") + " (*.gt5race)|*.gt5race|*.*|*.*" })
            {
                if (d.ShowDialog(this) != DialogResult.OK) return;
                Tool(new List<string> { RaceUi.Maker(P), "check", d.FileName, "--json" }, delegate (Dictionary<string, object> r) { Fill(RaceUi.Sub(r, "race")); });
            }
        }

        void SaveFile()
        {
            if (races.Count == 0) { Say(T.Get("rm.noraces")); return; }
            using (var d = new SaveFileDialog { Filter = T.Get("rm.filter") + " (*.gt5race)|*.gt5race", FileName = name.Text.Trim() + ".gt5race" })
            {
                if (d.ShowDialog(this) != DialogResult.OK) return;
                string tmp = WriteTemp();
                Tool(new List<string> { RaceUi.Maker(P), "check", tmp, "--json" }, delegate (Dictionary<string, object> r)
                {
                    try { File.Copy(tmp, d.FileName, true); Say(string.Format(T.Get("rm.saved"), d.FileName)); }
                    catch (Exception ex) { Say(string.Format(T.Get("rm.fail"), ex.Message)); }
                });
            }
        }

        // A race read by race_maker.py (its compact form: fields left out have their defaults) into the boxes.
        void Fill(Dictionary<string, object> d)
        {
            if (d == null) return;
            name.Text = ModTools.Str(d, "name");
            note = ModTools.Str(d, "note"); author = ModTools.Str(d, "author");
            races.Clear();
            foreach (var r in ModTools.Rows(d, "races")) races.Add(r);
            var f = RaceUi.Sub(d, "field");
            cars.Text = string.Join(" ", RaceUi.Strings(f, "cars").ToArray());
            count.Value = Math.Max(count.Minimum, Math.Min(count.Maximum, RaceUi.Int(f, "count", 12)));
            skill = RaceUi.Int(f, "skill", 100);
            Pick(grid, f != null && f.ContainsKey("grid") ? ModTools.Str(f, "grid") : "back");
            keepRules = RaceUi.Sub(d, "rules") ?? new Dictionary<string, object>();
            power.Value = Math.Max(0, Math.Min(2000, RaceUi.Int(keepRules, "max_power", 0)));
            pp.Value = Math.Max(0, Math.Min(1000, RaceUi.Int(keepRules, "max_pp", 0)));
            Pick(tyres, ModTools.Str(keepRules, "tyres"));
            Pick(drive, ModTools.Str(keepRules, "drive"));
            keepOptions = RaceUi.Sub(d, "options") ?? new Dictionary<string, object>();
            ShowRaces();
            Say(T.Get("rm.opened"));
        }

        static void Pick(ComboBox box, string key)
        {
            for (int i = 0; i < box.Items.Count; i++) if (((RaceItem)box.Items[i]).Key == key) { box.SelectedIndex = i; return; }
        }

        // The launcher's --screenshot: this window off-screen with a made-up race (no script runs), as launcher_racemaker.png.
        public static void Screenshot(Paths p, string dir)
        {
            using (var f = new RaceMakerForm(p))
            {
                f.trackRows = new List<Dictionary<string, object>> {
                    new Dictionary<string, object> { { "label", "grandvalley_east" }, { "name", "Grand Valley East" }, { "reverse", true }, { "grid", 12 } },
                    new Dictionary<string, object> { { "label", "suzuka_wet" }, { "name", "Suzuka Circuit (wet)" }, { "rain", true }, { "grid", 12 } } };
                f.placeRows = new List<Dictionary<string, object>> {
                    new Dictionary<string, object> { { "place", 106 }, { "level", 2 }, { "races", 2 }, { "tracks", new[] { "new_fisco" } } } };
                f.FillTracks();
                f.Fill(new Dictionary<string, object> { { "name", "Muscle Sunday" },
                    { "races", new ArrayList { new Dictionary<string, object> { { "track", "grandvalley_east" }, { "laps", 5 }, { "prize", new[] { 270725 } } },
                                               new Dictionary<string, object> { { "track", "suzuka_wet" }, { "laps", 10 }, { "weather", "changing" }, { "prize", new[] { 300000 } } } } },
                    { "field", new Dictionary<string, object> { { "cars", new[] { "mustang_mach1_71", "camaro_ss_69", "charger_440_rt_70" } } } },
                    { "rules", new Dictionary<string, object> { { "max_power", 420 }, { "tyres", "sports_medium" } } } });
                RaceUi.Shot(f, Path.Combine(dir, "launcher_racemaker.png"));
            }
        }
    }

    // ---- Seasonal Events -------------------------------------------------------------------------------------------
    // The packs in GT5\seasonal (seasonal.py): this week's first, each one's races and rules, put in / taken out of the
    // game, your results on this PC, and the prize car once every race is won.
    class SeasonalForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        protected override bool ShowWithoutActivation { get { return Program.Screenshot; } }
        readonly Paths P;
        readonly ListBox packList, raceList;
        readonly Label week, detail, state;
        readonly FlatButton put, take, won, claim;
        List<Dictionary<string, object>> packs = new List<Dictionary<string, object>>(), results = new List<Dictionary<string, object>>();
        Dictionary<string, object> shown;
        string thisWeek = "";
        bool busy;
        public bool Changed;
        public readonly List<string> Mods = new List<string>();   // race mods put in or taken out here

        public SeasonalForm(Paths p)
        {
            P = p;
            Text = T.Get("sea.title");
            ClientSize = new Size(780, 620);
            RaceUi.Dark(this);
            int x = 20, y = 14;
            Controls.Add(new Label { Text = T.Get("sea.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 38;
            var intro = RaceUi.Dim(T.Get("sea.intro"), x, y, 740);
            Controls.Add(intro);
            y += intro.PreferredHeight + 8;
            week = new Label { AutoSize = true, Location = new Point(x, y), Font = Look.F(10f, FontStyle.Bold) };
            Controls.Add(week);
            y += 28;
            packList = new ListBox { Location = new Point(x, y), Size = new Size(320, 300), BackColor = Look.Panel, ForeColor = Look.Text,
                                     BorderStyle = BorderStyle.FixedSingle, HorizontalScrollbar = true };
            packList.SelectedIndexChanged += delegate { ShowPack(); };
            Controls.Add(packList);
            detail = new Label { Location = new Point(x + 334, y), AutoSize = true, MaximumSize = new Size(406, 0), Font = Look.F(9f, FontStyle.Regular) };
            Controls.Add(detail);
            raceList = new ListBox { Location = new Point(x + 334, y + 110), Size = new Size(406, 190), BackColor = Look.Panel, ForeColor = Look.Text,
                                     BorderStyle = BorderStyle.FixedSingle, HorizontalScrollbar = true };
            Controls.Add(raceList);
            y += 312;
            put = RaceUi.Button(T.Get("sea.install"), x, y, 180, true);
            put.Click += delegate { Run("install"); };
            take = RaceUi.Button(T.Get("sea.remove"), x + 190, y, 150, false);
            take.Click += delegate { Run("remove"); };
            won = RaceUi.Button(T.Get("sea.won"), x + 350, y, 190, false);
            won.Click += delegate { MarkWon(); };
            claim = RaceUi.Button(T.Get("sea.claim"), x + 550, y, 190, true);
            claim.Click += delegate { Run("claim"); };
            Controls.Add(put); Controls.Add(take); Controls.Add(won); Controls.Add(claim);
            y += 42;
            var folder = RaceUi.Button(T.Get("sea.folder"), x, y, 220, false);
            folder.Click += delegate { try { Directory.CreateDirectory(Path.Combine(P.Gt5, "seasonal")); Process.Start("explorer.exe", "\"" + Path.Combine(P.Gt5, "seasonal") + "\""); } catch { } };
            var lapsBtn = RaceUi.Button(T.Get("lapopen"), x + 230, y, 180, false);
            lapsBtn.Click += delegate { using (var f = new LapsForm(P)) f.ShowDialog(this); };
            Controls.Add(folder); Controls.Add(lapsBtn);
            y += 42;
            state = new Label { ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, y),
                                Size = new Size(600, ClientSize.Height - y - 8) };
            Controls.Add(state);
            var close = RaceUi.Button(T.Get("uw.close"), 640, ClientSize.Height - 46, 120, false);
            close.Click += delegate { Close(); };
            Controls.Add(close);
            Shown += delegate
            {
                try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { }
                if (!Program.Screenshot) Read(null);
            };
        }

        void Say(string t) { state.Text = t; }

        // The packs and this PC's results (seasonal.py list, then results).
        void Read(string selectId)
        {
            if (!ModTools.Ready(P, RaceUi.Seasonal(P))) { Say(T.Get("fail.update")); return; }
            ModTools.Run(this, P, new List<string> { RaceUi.Seasonal(P), "list", "--json" }, delegate (int c1, string o1, string e1)
            {
                var r = ModTools.Json(o1);
                packs = r != null ? ModTools.Rows(r, "packs") : new List<Dictionary<string, object>>();
                thisWeek = ModTools.Str(r, "this_week");
                ModTools.Run(this, P, new List<string> { RaceUi.Seasonal(P), "results", "--json" }, delegate (int c2, string o2, string e2)
                {
                    var q = ModTools.Json(o2);
                    results = q != null ? ModTools.Rows(q, "packs") : new List<Dictionary<string, object>>();
                    FillPacks(selectId ?? thisWeek);
                    if (packs.Count == 0) Say(T.Get("sea.none"));
                });
            });
        }

        Dictionary<string, object> ResultOf(string id)
        {
            foreach (var r in results) if (ModTools.Str(r, "pack") == id) return r;
            return null;
        }

        void FillPacks(string select)
        {
            packList.Items.Clear();
            week.Text = "";
            foreach (var pk in packs)
            {
                string id = ModTools.Str(pk, "id");
                packList.Items.Add(new RaceItem((id == thisWeek ? "* " : "") + ModTools.Str(pk, "title"), id, pk));
                if (id == thisWeek) week.Text = string.Format(T.Get("sea.week"), ModTools.Str(pk, "title"));
            }
            for (int i = 0; i < packList.Items.Count; i++) if (((RaceItem)packList.Items[i]).Key == select) packList.SelectedIndex = i;
            if (packList.SelectedIndex < 0 && packList.Items.Count > 0) packList.SelectedIndex = 0;
            ShowPack();
        }

        void ShowPack()
        {
            var it = packList.SelectedItem as RaceItem;
            shown = it != null ? it.D : null;
            raceList.Items.Clear();
            bool has = shown != null;
            put.Enabled = take.Enabled = won.Enabled = claim.Enabled = has;
            if (!has) { detail.Text = ""; return; }
            var res = ResultOf(it.Key);
            var sb = new StringBuilder();
            string ran = ModTools.Str(shown, "ran");
            sb.Append(ModTools.Str(shown, "title"));
            if (ran != "") sb.Append(" (" + string.Format(T.Get("sea.ran"), ran) + ")");
            if (res != null && ModTools.True(res, "in_game")) sb.Append(" - " + T.Get("sea.ingame"));
            sb.Append("\n");
            string car = ModTools.Str(shown, "prize_car");
            sb.Append(car != "" ? string.Format(T.Get("sea.car"), car) : T.Get("sea.nocar"));
            sb.Append("\n" + T.Get("sea.sourcesnote"));
            detail.Text = sb.ToString();
            var tracks = RaceUi.Strings(shown, "tracks");
            var rr = res != null ? ModTools.Rows(res, "races") : new List<Dictionary<string, object>>();
            for (int i = 0; i < tracks.Count; i++)
            {
                string line = (i + 1) + ". " + tracks[i];
                if (i < rr.Count)
                {
                    if (ModTools.True(rr[i], "won")) line += "  - " + T.Get("sea.wonmark");
                    string lap = RaceUi.LapText(RaceUi.Int(rr[i], "best_lap_ms", 0));
                    if (lap != "") line += "  - " + string.Format(T.Get("sea.best"), lap);
                }
                raceList.Items.Add(line);
            }
            bool inGame = res != null && ModTools.True(res, "in_game");
            take.Enabled = inGame;
            won.Enabled = res != null;
            claim.Enabled = res != null && car != "" && ModTools.True(res, "all_won") && !ModTools.True(res, "claimed");
            if (res != null && ModTools.True(res, "claimed")) Say(T.Get("sea.claimed"));
        }

        void Run(string what)
        {
            var it = packList.SelectedItem as RaceItem;
            if (it == null || busy) return;
            busy = true;
            Say(T.Get("rm.working"));
            ModTools.Run(this, P, new List<string> { RaceUi.Seasonal(P), what, it.Key, "--json" }, delegate (int code, string o, string e)
            {
                busy = false;
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok"))
                {
                    string why = ModTools.Str(r, "why");
                    Say(why == "game" ? T.Get("fail.game") : string.Format(T.Get("rm.fail"), r != null ? ModTools.Str(r, "text") : ModTools.LastLine(o, e)));
                    return;
                }
                Changed = true;
                RaceUi.NoteMods(Mods, r);
                if (what == "install") Say(T.Get("sea.done.install") + "\n" + string.Join("\n", RaceUi.Strings(r, "notes").ToArray()));
                else if (what == "remove") Say(T.Get("sea.done.remove"));
                else Say(T.Get("sea.done.claim"));
                Read(it.Key);
            });
        }

        void MarkWon()
        {
            var it = packList.SelectedItem as RaceItem;
            if (it == null || raceList.SelectedIndex < 0) { Say(T.Get("sea.pickrace")); return; }
            // one script at a time: a mark written while "Get the prize car" runs could put "claimed" back to false
            if (busy) return;
            busy = true;
            var res = ResultOf(it.Key);
            var rr = res != null ? ModTools.Rows(res, "races") : null;
            bool now = rr != null && raceList.SelectedIndex < rr.Count && ModTools.True(rr[raceList.SelectedIndex], "won");
            ModTools.Run(this, P, new List<string> { RaceUi.Seasonal(P), "mark", it.Key, (raceList.SelectedIndex + 1).ToString(CultureInfo.InvariantCulture),
                                                     now ? "clear" : "won", "--json" }, delegate (int code, string o, string e) { busy = false; Read(it.Key); });
        }

        // The launcher's --screenshot: this window off-screen with made-up packs (no script runs), as launcher_seasonal.png.
        public static void Screenshot(Paths p, string dir)
        {
            using (var f = new SeasonalForm(p))
            {
                f.packs = new List<Dictionary<string, object>> {
                    new Dictionary<string, object> { { "id", "classic-muscle-500" }, { "title", "500PP Classic Muscle Car Championship" }, { "ran", "2013-11" },
                        { "prize_car", "gt40_race_69" }, { "tracks", new[] { "Grand Valley East", "Trial Mountain", "Special Stage Route 5", "Nurburgring Nordschleife" } } },
                    new Dictionary<string, object> { { "id", "k-car-355" }, { "title", "355PP Lightweight K-Car Cup" }, { "ran", "2013-11" },
                        { "prize_car", "s800_rsc_68" }, { "tracks", new[] { "Suzuka Circuit East", "Deep Forest Raceway" } } } };
                f.results = new List<Dictionary<string, object>> {
                    new Dictionary<string, object> { { "pack", "classic-muscle-500" }, { "in_game", true },
                        { "races", new ArrayList { new Dictionary<string, object> { { "won", true }, { "best_lap_ms", 83456 } },
                                                   new Dictionary<string, object> { { "won", false }, { "best_lap_ms", 0 } } } } } };
                f.thisWeek = "classic-muscle-500";
                f.FillPacks("classic-muscle-500");
                RaceUi.Shot(f, Path.Combine(dir, "launcher_seasonal.png"));
            }
        }
    }

    // The two windows from the Mods page; the page is drawn again when one put something in or took it out.
    partial class LauncherForm
    {
        void OpenRaceWindow(bool seasonal)
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            bool changed;
            List<string> mods;
            if (seasonal) using (var f = new SeasonalForm(P)) { f.ShowDialog(this); changed = f.Changed; mods = f.Mods; }
            else using (var f = new RaceMakerForm(P)) { f.ShowDialog(this); changed = f.Changed; mods = f.Mods; }
            if (!changed) return;
            // A race mod put in here is on, as its mod.json says: a Mods page untick of the same name before
            // (GT5_MOD_RACE_...=0, left in settings.bat when the scripts delete the folder) would keep it off unseen.
            // One taken out loses its switch as the Mods page's own Remove does.
            if (mods.Count > 0)
            {
                foreach (string n in mods) S.V.Remove("GT5_MOD_" + n.Replace("-", "_").ToUpperInvariant());
                SaveQuiet();
            }
            RebuildModsPage();
            status.Text = T.Get("mods.val.done");
        }
    }
}
