// GT5 Launcher: the Car collection window (Mods page > Save editing), from scripts\save_tracker.py. Built with
// GT5Launcher.cs into one exe (build-launcher.ps1 compiles every GT5Launcher*.cs of this folder). C# 5 only.
//
// Read only: the save is read, never changed, so this works with the game running. Every name and number comes
// from the player's own save and game files at run time (the script says from where); nothing of the game is here.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace Gt5Launcher
{
    partial class LauncherForm
    {
        // Car collection (scripts\save_tracker.py cars): read only, so no check for a running game.
        void OpenCollection()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (!ModTools.Ready(P, CollectionForm.Tool(P))) { strip.Note("mods.saves", "fail.update"); return; }
            using (var f = new CollectionForm(P, null, delegate (string k) { return S.Get(k); },
                                              delegate (string k, string v) { S.Set(k, v); SaveQuiet(); }))
                f.ShowDialog(this);
        }

        // --screenshot: the window drawn off screen, only for a test GT5 folder named in GT5_SHOT_SAVE (never the
        // player's own save: the pictures are for the README).
        void TrackerShots(string dir)
        {
            string gt5 = Environment.GetEnvironmentVariable("GT5_SHOT_SAVE") ?? "";
            if (gt5 == "" || !Directory.Exists(gt5) || !ModTools.Ready(P, CollectionForm.Tool(P))) return;
            using (var f = new CollectionForm(P, gt5, delegate (string k) { return ""; }, delegate (string k, string v) { }))
            {
                f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                f.Show(); Application.DoEvents();
                f.ShotPick();
                Application.DoEvents();
                using (var bmp = new Bitmap(f.Width, f.Height))
                {
                    f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                    bmp.Save(Path.Combine(dir, "launcher_collection.png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                f.Close();
            }
        }
    }

    // The cars of the game against the garage, and where to get each one.
    class CollectionForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        public static string Tool(Paths p) { return Path.Combine(p.Gt5, "scripts", "save_tracker.py"); }

        readonly Paths P;
        readonly string gt5;                       // another GT5 folder (the screenshot's test copy), or null
        readonly Func<string, string> getSetting;
        readonly Action<string, string> setSetting;
        readonly Label sum, notice, state;
        readonly CheckBox listBox;
        readonly TextBox find, details;
        readonly ComboBox show, maker, country, kind, way;
        readonly ListView list;
        readonly List<Dictionary<string, object>> cars = new List<Dictionary<string, object>>();
        int lotDays = 30;
        bool filling;

        public CollectionForm(Paths p, string otherGt5, Func<string, string> get, Action<string, string> set)
        {
            P = p; gt5 = otherGt5; getSetting = get; setSetting = set;
            Text = T.Get("col.title");
            ClientSize = new Size(1120, 780);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16, w = ClientSize.Width - 40;
            Controls.Add(new Label { Text = T.Get("col.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("col.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(w, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 10;
            sum = new Label { Font = Look.F(10f, FontStyle.Bold), Location = new Point(x, y), Size = new Size(w, 44) };
            Controls.Add(sum);
            y += 48;
            notice = new Label { ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y), Size = new Size(w, 34) };
            Controls.Add(notice);
            y += 36;
            listBox = new DarkCheck { Text = T.Get("col.listbox"), AutoSize = true, Location = new Point(x, y), ForeColor = Look.Text,
                                     Checked = getSetting("GT5_CAR_LIST") == "1" };
            listBox.CheckedChanged += delegate { if (!filling) setSetting("GT5_CAR_LIST", listBox.Checked ? "1" : ""); };
            Controls.Add(listBox);
            y += 32;
            Controls.Add(new Label { Text = T.Get("col.find"), AutoSize = true, Location = new Point(x, y + 3) });
            find = new TextBox { Location = new Point(x + 60, y), Width = 170, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle };
            find.TextChanged += delegate { Fill(); };
            Controls.Add(find);
            show = Combo(x + 240, y, 160);
            maker = Combo(x + 410, y, 180);
            country = Combo(x + 600, y, 140);
            kind = Combo(x + 750, y, 170);
            way = Combo(x + 930, y, 150);
            show.Items.AddRange(new object[] { T.Get("col.show.all"), T.Get("col.show.missing"), T.Get("col.show.have") });
            kind.Items.AddRange(new object[] { T.Get("col.kind.all"), T.Get("col.kind.premium"), T.Get("col.kind.standard") });
            way.Items.AddRange(new object[] { T.Get("col.way.all"), T.Get("col.way.dealer"), T.Get("col.way.used"), T.Get("col.way.prize"),
                                              T.Get("col.way.gift"), T.Get("col.way.code"), T.Get("col.way.none") });
            maker.Items.Add(new Choice("", T.Get("col.maker.all")));
            country.Items.Add(new Choice("", T.Get("col.country.all")));
            show.SelectedIndex = kind.SelectedIndex = way.SelectedIndex = maker.SelectedIndex = country.SelectedIndex = 0;
            y += 34;
            list = new ListView { View = View.Details, HeaderStyle = ColumnHeaderStyle.Nonclickable, FullRowSelect = true, HideSelection = false,
                                  MultiSelect = false, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None,
                                  Location = new Point(x, y), Size = new Size(w, 380) };
            list.Columns.Add(T.Get("col.c.car"), 300); list.Columns.Add(T.Get("col.c.maker"), 130); list.Columns.Add(T.Get("col.c.country"), 120);
            list.Columns.Add(T.Get("col.c.year"), 50); list.Columns.Add(T.Get("col.c.kind"), 100); list.Columns.Add(T.Get("col.c.have"), 50);
            list.Columns.Add(T.Get("col.c.ways"), 300);
            list.SelectedIndexChanged += delegate { Details(); };
            Controls.Add(list);
            y += 386;
            details = new TextBox { Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, BackColor = Look.Panel, ForeColor = Look.Text,
                                    BorderStyle = BorderStyle.None, Location = new Point(x, y), Size = new Size(w, ClientSize.Height - 56 - y), Font = Look.F(9f, FontStyle.Regular) };
            Controls.Add(details);
            state = new Label { ForeColor = Look.Text, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, ClientSize.Height - 50),
                                Size = new Size(w - 140, 40), TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(ClientSize.Width - 140, ClientSize.Height - 46), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(close);
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } Read(); };
        }

        ComboBox Combo(int x, int y, int w)
        {
            var c = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Location = new Point(x, y), Width = w, BackColor = Look.Panel,
                                   ForeColor = Look.Text, FlatStyle = FlatStyle.Flat };
            c.SelectedIndexChanged += delegate { Fill(); };
            Controls.Add(c);
            return c;
        }

        static int Int(Dictionary<string, object> d, string k)
        {
            int v;
            return int.TryParse(ModTools.Str(d, k), NumberStyles.Integer, CultureInfo.InvariantCulture, out v) ? v : 0;
        }
        static string Num(int v) { return v.ToString("N0", CultureInfo.InvariantCulture); }

        // A text of the table with this key, or the fallback when the table has none (a country or maker it doesn't know).
        static string Or(string key, string fallback) { string t = T.Get(key); return t == key ? fallback : t; }

        string Why(Dictionary<string, object> r, string o, string e)
        {
            switch (ModTools.Str(r, "why"))
            {
                case "nosave": return T.Get("save.nosave");
                case "layout": case "many": return T.Get("se.layout");
                case "cars": return T.Get("ge.nocars");
            }
            return string.Format(T.Get("col.fail"), r != null ? ModTools.Str(r, "text") : ModTools.LastLine(o, e));
        }

        void Read()
        {
            state.Text = T.Get("se.wait");
            var args = new List<string> { Tool(P), "cars", "--json", "--lang", T.Lang };
            if (gt5 != null) { args.Add("--gt5"); args.Add(gt5); }
            if (Program.Screenshot) { int c; string o, e; ModTools.Exec(P, args, out c, out o, out e); Got(c, o, e); return; }
            ModTools.Run(this, P, args, Got);
        }

        void Got(int code, string o, string e)
        {
            var r = ModTools.Json(o);
            if (code != 0 || r == null || !ModTools.True(r, "ok")) { state.Text = Why(r, o, e); return; }
            cars.Clear();
            cars.AddRange(ModTools.Rows(r, "cars"));
            lotDays = Int(r, "lot_days");
            int garage = Int(r, "garage"), known = Int(r, "known"), haveKnown = Int(r, "have_known");
            sum.Text = string.Format(T.Get("col.sum"), Num(garage), Num(Int(r, "models"))) + "  " +
                       (garage >= 1000 ? T.Get("col.k1000.done") : string.Format(T.Get("col.k1000"), Num(1000 - garage))) + "\n" +
                       string.Format(T.Get("col.known"), Num(known), Num(haveKnown), known > 0 ? (100 * haveKnown / known) : 0);
            var n = new List<string>();
            if (!ModTools.True(r, "list")) n.Add(T.Get("col.nolist"));
            else if (Int(r, "list_missing") > 0) n.Add(string.Format(T.Get("col.listold"), Num(Int(r, "list_missing"))));
            if (ModTools.True(r, "premium_only")) n.Add(T.Get("col.premium"));
            if (!ModTools.True(r, "lot_checked")) n.Add(T.Get("col.lot2xx"));
            notice.Text = string.Join(" ", n.ToArray());
            // The makers and countries of the list, each with how many you have of how many.
            filling = true;
            var makers = new SortedDictionary<string, int[]>(StringComparer.CurrentCultureIgnoreCase);
            var countries = new SortedDictionary<string, int[]>(StringComparer.OrdinalIgnoreCase);
            var makerKey = new Dictionary<string, string>();
            foreach (var c in cars)
            {
                if (ModTools.True(c, "apart")) continue;
                string m = ModTools.Str(c, "maker_name"), k = ModTools.Str(c, "country");
                bool have = Int(c, "have") > 0;
                if (m != "") { int[] a; if (!makers.TryGetValue(m, out a)) makers[m] = a = new int[2]; a[1]++; if (have) a[0]++; makerKey[m] = ModTools.Str(c, "maker"); }
                if (k != "") { int[] a; if (!countries.TryGetValue(k, out a)) countries[k] = a = new int[2]; a[1]++; if (have) a[0]++; }
            }
            maker.Items.Clear(); maker.Items.Add(new Choice("", T.Get("col.maker.all")));
            foreach (var kv in makers) maker.Items.Add(new Choice(kv.Key, string.Format(T.Get("col.of"), kv.Key, kv.Value[0], kv.Value[1])));
            country.Items.Clear(); country.Items.Add(new Choice("", T.Get("col.country.all")));
            foreach (var kv in countries)
                country.Items.Add(new Choice(kv.Key, string.Format(T.Get("col.of"), Or("col.cty." + kv.Key, kv.Key), kv.Value[0], kv.Value[1])));
            maker.SelectedIndex = country.SelectedIndex = 0;
            filling = false;
            state.Text = "";
            Fill();
        }

        bool HasWay(Dictionary<string, object> c, int pick)
        {
            var ways = ModTools.Rows(c, "ways");
            if (pick == 6) return ways.Count == 0;
            foreach (var w in ways)
            {
                string h = ModTools.Str(w, "how");
                if ((pick == 1 && h == "dealer") || (pick == 2 && h == "used") || (pick == 3 && h == "prize") || (pick == 4 && h == "gift") ||
                    (pick == 5 && (h == "voucher" || h == "dlc"))) return true;
            }
            return false;
        }

        void Fill()
        {
            if (filling || list == null) return;
            string[] words = find.Text.Trim().ToLowerInvariant().Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            var mk = maker.SelectedItem as Choice; var ct = country.SelectedItem as Choice;
            list.BeginUpdate(); list.Items.Clear();
            int shown = 0;
            foreach (var c in cars)
            {
                int have = Int(c, "have");
                bool apart = ModTools.True(c, "apart");
                if (show.SelectedIndex == 1 && have > 0) continue;
                if (show.SelectedIndex == 2 && have == 0) continue;
                if (mk != null && mk.Value != "" && ModTools.Str(c, "maker_name") != mk.Value) continue;
                if (ct != null && ct.Value != "" && ModTools.Str(c, "country") != ct.Value) continue;
                string k = ModTools.Str(c, "kind");
                if (kind.SelectedIndex == 1 && k != "premium") continue;
                if (kind.SelectedIndex == 2 && k != "standard") continue;
                if (way.SelectedIndex > 0 && !HasWay(c, way.SelectedIndex)) continue;
                string name = ModTools.Str(c, "name"), text = (name + " " + ModTools.Str(c, "maker_name") + " " + ModTools.Str(c, "label")).ToLowerInvariant();
                bool ok = true;
                foreach (string wd in words) if (text.IndexOf(wd, StringComparison.Ordinal) < 0) { ok = false; break; }
                if (!ok) continue;
                var it = new ListViewItem(name);
                it.SubItems.Add(ModTools.Str(c, "maker_name"));
                string cty = ModTools.Str(c, "country");
                it.SubItems.Add(cty == "" ? "" : Or("col.cty." + cty, cty));
                int year = Int(c, "year");
                it.SubItems.Add(year > 0 ? year.ToString(CultureInfo.InvariantCulture) : "");
                it.SubItems.Add(apart ? T.Get("col.apart") : k == "premium" ? T.Get("col.kind.premium") : k == "standard" ? T.Get("col.kind.standard") : "");
                it.SubItems.Add(apart ? "?" : have > 0 ? have.ToString(CultureInfo.InvariantCulture) : "");
                var ways = ModTools.Rows(c, "ways");
                it.SubItems.Add(ways.Count == 0 ? T.Get("col.w.none") : ways.Count == 1 ? WayText(ways[0]) : string.Format(T.Get("col.w.more"), WayText(ways[0]), ways.Count - 1));
                if (have > 0) it.ForeColor = Look.Dim;
                it.Tag = c;
                list.Items.Add(it);
                shown++;
            }
            list.EndUpdate();
            details.Text = "";
            if (state.Text == "" || state.Tag as string == "count") { state.Text = string.Format(T.Get("col.count"), Num(shown)); state.Tag = "count"; }
        }

        void Details()
        {
            var c = list.SelectedItems.Count == 1 ? list.SelectedItems[0].Tag as Dictionary<string, object> : null;
            if (c == null) { details.Text = ""; return; }
            var lines = new List<string>();
            lines.Add(ModTools.Str(c, "name") + (Int(c, "have") > 0 ? "  " + string.Format(T.Get("col.d.have"), Int(c, "have")) : ""));
            string label = ModTools.Str(c, "label");
            if (label != "") lines.Add(string.Format(T.Get("col.d.label"), label));
            if (ModTools.True(c, "apart")) lines.Add(T.Get("col.d.apart"));
            var ways = ModTools.Rows(c, "ways");
            if (ways.Count == 0) lines.Add("- " + T.Get("col.w.none"));
            foreach (var w in ways) lines.Add("- " + WayText(w));
            details.Text = string.Join("\r\n", lines.ToArray());
        }

        static string Cat(int i) { return i >= 0 && i <= 5 ? T.Get("col.cat" + i) : "?"; }
        static string Medal(int m) { return m == 0 ? T.Get("lc.gold") : m == 1 ? T.Get("lc.silver") : m == 2 ? T.Get("lc.bronze") : "?"; }

        // A way to get a car, in the player's language (save_tracker.py's "ways").
        string WayText(Dictionary<string, object> w)
        {
            string how = ModTools.Str(w, "how");
            switch (how)
            {
                case "dealer":
                {
                    int lv = Int(w, "level");
                    return lv > 0 ? string.Format(T.Get("col.w.dealer.lv"), lv) : T.Get("col.w.dealer");
                }
                case "used":
                {
                    if (ModTools.Str(w, "next") == "") return string.Format(T.Get("col.w.used.later"), lotDays);
                    int n = Int(w, "next");
                    string s = string.Format(T.Get("col.w.used"), n == 0 ? T.Get("col.w.today") : string.Format(T.Get("col.w.days"), n),
                                             Num(Int(w, "km")), Num(Int(w, "price")));
                    return ModTools.True(w, "sold") ? s + " " + T.Get("col.w.sold") : s;
                }
                case "voucher": return T.Get("col.w.voucher");
                case "dlc": return T.Get("col.w.dlc");
                case "gift":
                {
                    var by = ModTools.Rows(w, "by");
                    if (by.Count == 0) return string.Format(T.Get("col.w.gift"), ModTools.Str(w, "list"));
                    var parts = new List<string>();
                    foreach (var b in by) parts.Add(WayText(b));
                    return string.Format(T.Get("col.w.giftby"), ModTools.Str(w, "list"), string.Join("; ", parts.ToArray()));
                }
                case "prize": break;
                default: return how;
            }
            string t;
            switch (ModTools.Str(w, "kind"))
            {
                case "alevel": t = string.Format(T.Get("col.w.alevel"), Int(w, "level")); break;
                case "blevel": t = string.Format(T.Get("col.w.blevel"), Int(w, "level")); break;
                case "aspec": t = string.Format(T.Get("col.w.aspec"), Cat(Int(w, "cat")), Int(w, "event")); break;
                case "bspec": t = string.Format(T.Get("col.w.bspec"), Cat(Int(w, "cat")), Int(w, "event")); break;
                case "aclear": t = string.Format(T.Get("col.w.aclear"), Cat(Int(w, "cat"))); break;
                case "bclear": t = string.Format(T.Get("col.w.bclear"), Cat(Int(w, "cat"))); break;
                case "licence":
                {
                    int l = Int(w, "lic");
                    string[] names = { "B", "A", "IC", "IB", "IA", "S" };
                    t = string.Format(T.Get("col.w.licence"), l >= 0 && l < names.Length ? names[l] : "?", Medal(Int(w, "medal")));
                    break;
                }
                case "special":
                {
                    string ev = Or("col.sp" + Int(w, "event"), "?");
                    int part = Int(w, "part");
                    t = part > 0 ? string.Format(T.Get("col.w.specialpart"), ev, part, Medal(Int(w, "medal")))
                                 : string.Format(T.Get("col.w.special"), ev, Medal(Int(w, "medal")));
                    break;
                }
                case "academy": t = T.Get("col.w.academy"); break;
                case "update": t = T.Get("col.w.update"); break;
                default: t = T.Get("col.w.other"); break;
            }
            return ModTools.True(w, "had") ? t + " " + T.Get("col.w.had") : t;
        }

        // --screenshot: a car with several ways picked, so the details show.
        public void ShotPick()
        {
            foreach (ListViewItem it in list.Items)
            {
                var c = it.Tag as Dictionary<string, object>;
                if (c != null && ModTools.Rows(c, "ways").Count >= 3) { it.Selected = true; it.EnsureVisible(); break; }
            }
        }
    }
}
