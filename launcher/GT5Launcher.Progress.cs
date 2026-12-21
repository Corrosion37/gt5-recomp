// GT5 Launcher: the Progress and trophies window (Mods page > Save editing), from scripts\save_tracker.py progress.
// Built with GT5Launcher.cs into one exe (build-launcher.ps1 compiles every GT5Launcher*.cs of this folder). C# 5 only.
//
// Read only: the save is read, never changed, so this works with the game running. The trophies' names and texts come
// from the game's own trophy file at run time (TrophySet, as in the Trophies window); whether one is earned comes from
// this port's trophy files; what is left for it comes from the save.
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
        void OpenProgress()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (!ModTools.Ready(P, CollectionForm.Tool(P))) { strip.Note("mods.saves", "fail.update"); return; }
            using (var f = new ProgressForm(P, null)) f.ShowDialog(this);
        }

        // --screenshot: only for a test GT5 folder named in GT5_SHOT_SAVE (see TrackerShots).
        void ProgressShots(string dir)
        {
            string gt5 = Environment.GetEnvironmentVariable("GT5_SHOT_SAVE") ?? "";
            if (gt5 == "" || !Directory.Exists(gt5) || !ModTools.Ready(P, CollectionForm.Tool(P))) return;
            using (var f = new ProgressForm(P, gt5))
            {
                f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                f.Show(); Application.DoEvents();
                using (var bmp = new Bitmap(f.Width, f.Height))
                {
                    f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                    bmp.Save(Path.Combine(dir, "launcher_progress.png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                f.Close();
            }
        }
    }

    class ProgressForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);

        readonly Paths P;
        readonly string gt5;                       // another GT5 folder (the screenshot's test copy), or null
        readonly Label sum, count, state;
        readonly CheckBox hidden;
        readonly ListView medals, trophies;
        readonly TextBox details;
        readonly Dictionary<int, Dictionary<string, object>> fromSave = new Dictionary<int, Dictionary<string, object>>();
        TrophySet set;
        bool read;

        public ProgressForm(Paths p, string otherGt5)
        {
            P = p; gt5 = otherGt5;
            Text = T.Get("pg.title");
            ClientSize = new Size(1120, 800);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16, w = ClientSize.Width - 40;
            Controls.Add(new Label { Text = T.Get("pg.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("pg.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(w, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 10;
            sum = new Label { Font = Look.F(10f, FontStyle.Bold), Location = new Point(x, y), Size = new Size(w, 24) };
            Controls.Add(sum);
            y += 28;
            Controls.Add(new Label { Text = T.Get("pg.medals"), Font = Look.F(10f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            Controls.Add(new Label { Text = T.Get("tro.title"), Font = Look.F(10f, FontStyle.Bold), AutoSize = true, Location = new Point(x + 545, y) });
            hidden = new DarkCheck { Text = T.Get("pg.hidden.show"), AutoSize = true, ForeColor = Look.Text, Location = new Point(x + 820, y - 2) };
            hidden.CheckedChanged += delegate { FillTrophies(); };
            Controls.Add(hidden);
            y += 26;
            medals = List(x, y, 530, 470);
            medals.Columns.Add(T.Get("pg.c.part"), 150);
            foreach (string k in new[] { "pg.c.gold", "pg.c.silver", "pg.c.bronze", "pg.c.other", "pg.c.none" }) medals.Columns.Add(T.Get(k), 72, HorizontalAlignment.Right);
            trophies = List(x + 545, y, w - 545, 470);
            trophies.Columns.Add(T.Get("pg.t.c.name"), 180); trophies.Columns.Add(T.Get("pg.t.c.grade"), 70);
            trophies.Columns.Add(T.Get("pg.t.c.earned"), 80); trophies.Columns.Add(T.Get("pg.t.c.save"), 95);
            trophies.Columns.Add(T.Get("pg.t.c.left"), 420);
            trophies.SelectedIndexChanged += delegate { Details(); };
            y += 476;
            details = new TextBox { Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, BackColor = Look.Panel, ForeColor = Look.Text,
                                    BorderStyle = BorderStyle.None, Location = new Point(x, y), Size = new Size(w, 76), Font = Look.F(9f, FontStyle.Regular) };
            Controls.Add(details);
            y += 82;
            count = new Label { ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y), Size = new Size(w, 22) };
            Controls.Add(count);
            state = new Label { ForeColor = Look.Text, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, ClientSize.Height - 50),
                                Size = new Size(w - 140, 40), TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(ClientSize.Width - 140, ClientSize.Height - 46), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(close);
            Load += delegate { if (Program.Screenshot) Read(); };
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } if (!Program.Screenshot) Read(); };
        }

        ListView List(int x, int y, int w, int h)
        {
            var l = new ListView { View = View.Details, HeaderStyle = ColumnHeaderStyle.Nonclickable, FullRowSelect = true, HideSelection = false,
                                   MultiSelect = false, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None,
                                   Location = new Point(x, y), Size = new Size(w, h) };
            Controls.Add(l);
            return l;
        }

        static int Int(Dictionary<string, object> d, string k)
        {
            int v;
            return int.TryParse(ModTools.Str(d, k), NumberStyles.Integer, CultureInfo.InvariantCulture, out v) ? v : 0;
        }
        static string Num(Dictionary<string, object> d, string k)
        {
            string s = ModTools.Str(d, k);
            long v;
            return long.TryParse(s, NumberStyles.Integer, CultureInfo.InvariantCulture, out v) ? v.ToString("N0", CultureInfo.InvariantCulture) : "?";
        }
        static Dictionary<string, object> Obj(Dictionary<string, object> d, string k)
        {
            object o;
            return d != null && d.TryGetValue(k, out o) ? o as Dictionary<string, object> : null;
        }

        void Read()
        {
            if (read) return;
            read = true;
            state.Text = T.Get("se.wait");
            try { set = TrophySet.Load(gt5 == null ? P : new Paths(gt5), T.Lang, false); } catch { set = null; }
            var args = new List<string> { CollectionForm.Tool(P), "progress", "--json" };
            if (gt5 != null) { args.Add("--gt5"); args.Add(gt5); }
            if (Program.Screenshot) { int c; string o, e; ModTools.Exec(P, args, out c, out o, out e); Got(c, o, e); return; }
            ModTools.Run(this, P, args, Got);
        }

        void Got(int code, string o, string e)
        {
            var r = ModTools.Json(o);
            if (code != 0 || r == null || !ModTools.True(r, "ok"))
            {
                string why = ModTools.Str(r, "why");
                state.Text = why == "nosave" ? T.Get("save.nosave") : why == "layout" ? T.Get("se.layout")
                           : string.Format(T.Get("pg.fail"), r != null ? ModTools.Str(r, "text") : ModTools.LastLine(o, e));
                return;
            }
            var lv = Obj(r, "levels"); var wins = Obj(r, "wins"); var done = Obj(r, "races_done");
            sum.Text = string.Format(T.Get("pg.sum"), Num(lv, "aspec"), Num(lv, "bspec"), Num(wins, "aspec"), Num(wins, "bspec"),
                                     Num(done, "aspec"), Num(done, "bspec"), Num(r, "credits"));
            medals.BeginUpdate(); medals.Items.Clear();
            foreach (var l in ModTools.Rows(r, "licences")) Medal(string.Format(T.Get("pg.lic"), ModTools.Str(l, "name")), l);
            foreach (var s in ModTools.Rows(r, "specials")) Medal(T.Get("col.sp" + Int(s, "event")), s);
            foreach (var s in ModTools.Rows(r, "series"))
                Medal((ModTools.Str(s, "side") == "aspec" ? "A-Spec " : "B-Spec ") + T.Get("col.cat" + Int(s, "cat")), s);
            medals.EndUpdate();
            fromSave.Clear();
            foreach (var t in ModTools.Rows(r, "trophies")) fromSave[Int(t, "id")] = t;
            state.Text = set == null ? T.Get("pg.notrp") : "";
            FillTrophies();
        }

        void Medal(string name, Dictionary<string, object> m)
        {
            var it = new ListViewItem(name);
            foreach (string k in new[] { "gold", "silver", "bronze", "other", "none" }) it.SubItems.Add(Int(m, k).ToString(CultureInfo.InvariantCulture));
            medals.Items.Add(it);
        }

        // The trophies of the game's own file (or by number without it), each with what the save says.
        void FillTrophies()
        {
            if (fromSave.Count == 0) return;
            trophies.BeginUpdate(); trophies.Items.Clear();
            int earned = 0, total = 0, nDone = 0, nLeft = 0, nUnknown = 0;
            var ids = new List<int>();
            var byId = new Dictionary<int, Trophy>();
            if (set != null) foreach (var t in set.List) { ids.Add(t.Id); byId[t.Id] = t; }
            else ids.AddRange(fromSave.Keys);
            foreach (int id in ids)
            {
                Trophy t; byId.TryGetValue(id, out t);
                Dictionary<string, object> s; fromSave.TryGetValue(id, out s);
                string st = s != null ? ModTools.Str(s, "state") : "unknown";
                total++;
                if (t != null && t.Earned) earned++;
                if (st == "done") nDone++; else if (st == "left") nLeft++; else nUnknown++;
                bool secret = t != null && t.Hidden && !t.Earned && !hidden.Checked;
                string name = secret ? T.Get("tro.hidden") : t != null && t.Name != "" ? t.Name : string.Format(T.Get("pg.tnum"), id);
                var it = new ListViewItem(name) { Tag = id };
                it.SubItems.Add(t != null ? T.Get("tro." + t.Grade.ToLowerInvariant()) : "");
                it.SubItems.Add(t != null && t.Earned ? T.Get("tro.earned") : "");
                it.SubItems.Add(T.Get("pg.st." + (st == "done" || st == "left" ? st : "unknown")));
                it.SubItems.Add(secret ? "" : LeftFor(s));
                if (st == "done" || (t != null && t.Earned)) it.ForeColor = Look.Dim;
                trophies.Items.Add(it);
            }
            trophies.EndUpdate();
            count.Text = string.Format(T.Get("pg.count"), earned, total, nDone, nLeft, nUnknown);
            Details();
        }

        static string Side(Dictionary<string, object> s, string k)
        {
            object o;
            return s.TryGetValue(k, out o) && o != null ? Convert.ToString(o, CultureInfo.InvariantCulture) : "-";
        }

        // What is left for one trophy, in the player's language, from the save's numbers.
        static string LeftFor(Dictionary<string, object> s)
        {
            if (s == null) return T.Get("pg.k.unknown");
            switch (ModTools.Str(s, "kind"))
            {
                case "gold": return string.Format(T.Get("pg.k.gold"), Int(s, "races"), Int(s, "bspec"), Int(s, "tests"), Int(s, "special"));
                case "level": return string.Format(T.Get("pg.k.level"), Int(s, "level"));
                case "ending": return T.Get("pg.k.ending");
                case "series": return string.Format(T.Get("pg.k.series"), Side(s, "aspec"), Side(s, "bspec"));
                case "licence": return string.Format(T.Get("pg.k.licence"), Int(s, "left"), Int(s, "tests"));
                case "special": return string.Format(T.Get("pg.k.special"), Int(s, "left"), Int(s, "races"));
                case "win": return string.Format(T.Get("pg.k.win"), Int(s, "wins"));
                case "garage": return string.Format(T.Get("pg.k.garage"), Int(s, "cars"));
                case "oldtimer": return Int(s, "oldest") > 0 ? string.Format(T.Get("pg.k.old"), Int(s, "oldest")) : T.Get("pg.k.old.none");
                case "decades":
                    var miss = new List<string>();
                    object o;
                    if (s.TryGetValue("missing", out o) && o is System.Collections.IEnumerable)
                        foreach (object d in (System.Collections.IEnumerable)o)
                        {
                            int y = Convert.ToInt32(d, CultureInfo.InvariantCulture);
                            miss.Add(y.ToString(CultureInfo.InvariantCulture) + "-" + ((y + 9) % 100).ToString("00", CultureInfo.InvariantCulture));
                        }
                    return miss.Count == 0 ? T.Get("pg.st.done") : string.Format(T.Get("pg.k.decades"), string.Join(", ", miss.ToArray()));
            }
            return T.Get("pg.k.unknown");
        }

        void Details()
        {
            if (trophies.SelectedItems.Count == 0) { details.Text = ""; return; }
            int id = (int)trophies.SelectedItems[0].Tag;
            Trophy t = null;
            if (set != null) foreach (var x in set.List) if (x.Id == id) { t = x; break; }
            Dictionary<string, object> s; fromSave.TryGetValue(id, out s);
            if (t != null && t.Hidden && !t.Earned && !hidden.Checked) { details.Text = T.Get("tro.hidden.detail"); return; }
            string head = t != null && t.Name != "" ? t.Name + "\r\n" + t.Detail : string.Format(T.Get("pg.tnum"), id);
            details.Text = head + "\r\n\r\n" + T.Get("pg.t.c.save") + ": " +
                           T.Get("pg.st." + (s != null && (ModTools.Str(s, "state") == "done" || ModTools.Str(s, "state") == "left") ? ModTools.Str(s, "state") : "unknown")) +
                           ". " + LeftFor(s);
        }
    }
}
