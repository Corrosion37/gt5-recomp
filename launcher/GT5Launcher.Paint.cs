// GT5 Launcher: a garage car's colour (Garage and gifts window > Colour...), from scripts\save_edit.py colours and
// set-colour. Built with GT5Launcher.cs into one exe (build-launcher.ps1 compiles every GT5Launcher*.cs). C# 5 only.
//
// The colours are the game's own list for each car (GT5\mods\car_colours.txt, written by the game with GT5_CAR_LIST=1);
// another number only with the "any colour" box ticked. The save is backed up before the change (save_edit.py's
// edit()), never written while the game runs, and the car you drive is left alone.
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
        // --screenshot: the colour window for car 2 of a test GT5 folder named in GT5_SHOT_SAVE (see TrackerShots).
        void PaintShots(string dir)
        {
            string gt5 = Environment.GetEnvironmentVariable("GT5_SHOT_SAVE") ?? "";
            if (gt5 == "" || !Directory.Exists(gt5) || !ModTools.Ready(P, ModTools.SaveEditTool(P))) return;
            using (var f = new PaintForm(P, gt5, "2", "", delegate { return false; }))
            {
                f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                f.Show(); Application.DoEvents();
                using (var bmp = new Bitmap(f.Width, f.Height))
                {
                    f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                    bmp.Save(Path.Combine(dir, "launcher_paint.png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                f.Close();
            }
        }
    }

    partial class GarageForm
    {
        FlatButton paintBtn;

        void AddPaintButton(int x, int y)
        {
            paintBtn = new FlatButton(T.Get("pt.button"), Look.Panel, Look.NavHot) { Location = new Point(x, y), Size = new Size(200, 32), Enabled = false };
            paintBtn.Click += delegate { OpenPaint(); };
            Controls.Add(paintBtn);
        }

        // The car you drive keeps its colour (the game keeps a copy of it elsewhere in the save).
        void PaintButton(Dictionary<string, object> c)
        {
            if (paintBtn != null) paintBtn.Enabled = !busy && c != null && !ModTools.True(c, "in_use");
        }

        void OpenPaint()
        {
            var c = Picked(cars);
            if (c == null || busy || ModTools.True(c, "in_use")) return;
            using (var f = new PaintForm(P, null, ModTools.Str(c, "id"), ModTools.Str(c, "name"), gameRunning))
            {
                f.ShowDialog(this);
                if (f.Saved != null) ReadGarage(f.Saved);
            }
        }
    }

    class PaintForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        readonly Paths P;
        readonly string gt5, id;
        readonly Func<bool> gameRunning;
        readonly Label car, notice, state;
        readonly ListView list;
        readonly CheckBox any;
        readonly NumericUpDown number;
        readonly FlatButton save;
        bool busy, read;
        int now = -1, anyMax = 30;
        public string Saved;   // what the save editor said, after a change

        public PaintForm(Paths p, string otherGt5, string carId, string name, Func<bool> running)
        {
            P = p; gt5 = otherGt5; id = carId; gameRunning = running;
            Text = T.Get("pt.title");
            ClientSize = new Size(560, 620);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16, w = ClientSize.Width - 40;
            Controls.Add(new Label { Text = T.Get("pt.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("pt.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(w, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 10;
            car = new Label { Text = name, Font = Look.F(10f, FontStyle.Bold), Location = new Point(x, y), Size = new Size(w, 24) };
            Controls.Add(car);
            y += 28;
            notice = new Label { ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y), Size = new Size(w, 36) };
            Controls.Add(notice);
            y += 38;
            list = new ListView { View = View.Details, HeaderStyle = ColumnHeaderStyle.Nonclickable, FullRowSelect = true, HideSelection = false,
                                  MultiSelect = false, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None,
                                  Location = new Point(x, y), Size = new Size(w, 220) };
            list.Columns.Add(T.Get("pt.c.n"), 60); list.Columns.Add(T.Get("pt.c.name"), w - 90);
            list.SelectedIndexChanged += delegate { Buttons(); };
            Controls.Add(list);
            y += 228;
            any = new CheckBox { Text = T.Get("pt.any"), AutoSize = true, ForeColor = Look.Text, Location = new Point(x, y) };
            any.CheckedChanged += delegate { Buttons(); };
            Controls.Add(any);
            number = new NumericUpDown { Location = new Point(x + w - 70, y - 2), Width = 70, Minimum = 0, Maximum = 30, BackColor = Look.Panel, ForeColor = Look.Text, Enabled = false };
            Controls.Add(number);
            y += 28;
            var anyHelp = new Label { Text = T.Get("pt.any.help"), ForeColor = Look.Dim, Font = Look.F(8.75f, FontStyle.Regular), Location = new Point(x + 18, y),
                                      MaximumSize = new Size(w - 18, 0), AutoSize = true };
            Controls.Add(anyHelp);
            y += anyHelp.PreferredHeight + 10;
            save = new FlatButton(T.Get("pt.save"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(x, y), Size = new Size(200, 34), Enabled = false };
            save.Click += delegate { Save(); };
            Controls.Add(save);
            state = new Label { ForeColor = Look.Text, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, ClientSize.Height - 56),
                                Size = new Size(w - 140, 46), TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(ClientSize.Width - 140, ClientSize.Height - 48), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(close);
            Load += delegate { if (Program.Screenshot) Read(); };
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } if (!Program.Screenshot) Read(); };
        }

        List<string> Args(params string[] a)
        {
            var l = new List<string> { ModTools.SaveEditTool(P) };
            l.AddRange(a);
            l.Add("--json");
            if (gt5 != null) { l.Add("--gt5"); l.Add(gt5); }
            return l;
        }

        string Why(Dictionary<string, object> r, string o, string e)
        {
            switch (ModTools.Str(r, "why"))
            {
                case "nosave": return T.Get("save.nosave");
                case "game": return T.Get("fail.game");
                case "layout": case "many": return T.Get("se.layout");
                case "in_use": return T.Get("ge.inuse");
                case "nolist": return T.Get("pt.nolist");
                case "colour": return T.Get("pt.notlisted");
            }
            return string.Format(T.Get("se.fail"), r != null ? ModTools.Str(r, "text") : ModTools.LastLine(o, e));
        }

        void Read()
        {
            if (read) return;
            read = true;
            busy = true; Buttons();
            state.Text = T.Get("se.wait");
            var args = Args("colours", "--id", id);
            if (Program.Screenshot) { int c; string o, e; ModTools.Exec(P, args, out c, out o, out e); Got(c, o, e); return; }
            ModTools.Run(this, P, args, Got);
        }

        void Got(int code, string o, string e)
        {
            busy = false;
            var r = ModTools.Json(o);
            if (code != 0 || r == null || !ModTools.True(r, "ok")) { state.Text = Why(r, o, e); Buttons(); return; }
            int.TryParse(ModTools.Str(r, "colour"), NumberStyles.Integer, CultureInfo.InvariantCulture, out now);
            int.TryParse(ModTools.Str(r, "any_max"), NumberStyles.Integer, CultureInfo.InvariantCulture, out anyMax);
            number.Maximum = Math.Max(0, anyMax);
            number.Value = Math.Max(0, Math.Min(anyMax, now));
            car.Text = string.Format(T.Get("pt.car"), ModTools.Str(r, "name"), now);
            notice.Text = !ModTools.True(r, "list") ? T.Get("pt.nolist") : !ModTools.True(r, "listed") ? T.Get("pt.none") : "";
            list.BeginUpdate(); list.Items.Clear();
            foreach (var c in ModTools.Rows(r, "colours"))
            {
                string n = ModTools.Str(c, "n");
                var it = new ListViewItem(n) { Tag = n };
                it.SubItems.Add(ModTools.Str(c, "name") + (n == now.ToString(CultureInfo.InvariantCulture) ? "  " + T.Get("pt.now") : ""));
                list.Items.Add(it);
            }
            list.EndUpdate();
            state.Text = "";
            Buttons();
        }

        void Buttons()
        {
            list.Enabled = !any.Checked;
            number.Enabled = any.Checked && !busy;
            save.Enabled = !busy && (any.Checked || list.SelectedItems.Count == 1);
        }

        void Save()
        {
            if (busy) return;
            if (gameRunning()) { state.Text = T.Get("fail.game"); return; }
            string n = any.Checked ? ((int)number.Value).ToString(CultureInfo.InvariantCulture)
                     : list.SelectedItems.Count == 1 ? (string)list.SelectedItems[0].Tag : null;
            if (n == null) return;
            var args = any.Checked ? Args("set-colour", "--id", id, "--colour", n, "--any") : Args("set-colour", "--id", id, "--colour", n);
            busy = true; Buttons();
            state.Text = T.Get("se.wait");
            ModTools.Run(this, P, args, delegate (int code, string o, string e)
            {
                busy = false;
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok")) { state.Text = Why(r, o, e); Buttons(); return; }
                Saved = string.Format(T.Get("pt.saved"), ModTools.Str(r, "id"), ModTools.Str(r, "colour"), ModTools.Str(r, "backup"));
                Close();
            });
        }
    }
}
