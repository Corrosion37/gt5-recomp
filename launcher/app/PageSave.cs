// Save: the profiles (one of them is in the game), their backups, and saves of RPCS3 or out of a zip.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    class PageSave : Page
    {
        Side side; readonly Dictionary<string, Answer> last = new Dictionary<string, Answer>(); int turn;
        string looked = "";                                      // the folder or the zip saves are brought over from; empty: the usual places
        bool Zip { get { return File.Exists(looked); } }
        SaveWork W { get { return A.Saves; } }
        public Side Side { get { return side; } }
        public void Open(string part) { side.Open(part); Read(); }

        public override void Shown() { if (side == null) Make(); side.Open(side.At != "" ? side.At : "profiles"); Read(); }
        public override void Refresh() { if (side == null || side.At == "" || Shell.At != "save") return; side.Again(); }
        public override Stop First() { return side == null ? null : side.First(); }
        public override bool Back() { return side.Back(); }

        void Make()
        {
            side = Side.OfPage(); Children.Add(side);
            foreach (string p in new[] { "profiles", "backups", "import" }) side.Part(p, T.Get("sv." + p));
            side.Fill = delegate (string id) { if (id == "profiles") Profiles(); else if (id == "backups") Backups(); else Import(); };
            side.Top = Top;
            foreach (var t in side.Tabs) t.Click += Read;
            W.Changed += delegate { last.Remove("profiles"); last.Remove("backups"); if (Shell != null && Shell.PageOf("save") == this && Shell.At == "save") Read(); };
        }
        // The part in sight, asked for once more. What was there stays until the answer comes.
        void Read()
        {
            string part = side.At; int mine = ++turn;
            if (part == "import" && last.ContainsKey(part)) return;
            Action<Answer> got = delegate (Answer a) { if (mine != turn) return; last[part] = a; if (side.At == part) side.Again(); };
            if (part == "profiles") W.Ask("save_profiles.py", new[] { "list" }, got);
            else if (part == "backups") W.Ask("save_backup.py", new[] { "list" }, got);
            else if (looked == "") W.Ask("save_import.py", new[] { "find" }, got);
            else W.Ask("save_import.py", new[] { "look", looked }, got);
        }

        FrameworkElement Top(string id)
        {
            var l = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 0, -1.5, 0) };
            if (id == "profiles") l.Children.Add(new Btn(T.Get("sv.new"), Look2.Plain, delegate { New("fresh", "sv.new"); }));
            else if (id == "backups") l.Children.Add(new Btn(T.Get("sv.backup"), Look2.Plain, BackUp));
            else { l.Children.Add(new Btn(T.Get("sv.zip"), Look2.Plain, ChooseZip) { Margin = new Thickness(0, 0, 12, 0) }); l.Children.Add(new Btn(T.Get("hd.folder"), Look2.Plain, Folder)); }
            var d = new DockPanel { Margin = new Thickness(12, 4, 12, 14) }; d.Children.Add(l); return d;
        }
        // The answer for this part; null: none yet, or it says itself why there is nothing.
        Answer Have(string part)
        {
            Answer a;
            if (!last.TryGetValue(part, out a)) { None("..."); return null; }
            if (!a.Ok) { None(SaveWork.Line(a)); return null; }
            return a;
        }
        void None(string text) { side.List.Children.Add(new Nothing(text, null) { Margin = new Thickness(0, 150, 0, 0) }); }
        public static string Size(double b) { return b < 1048576 ? Math.Max(1, Math.Round(b / 1024)).ToString("0", CultureInfo.CurrentCulture) + " " + T.Get("unit.kb") : (b / 1048576).ToString("0.#", CultureInfo.CurrentCulture) + " " + T.Get("unit.mb"); }
        static double Num(Dictionary<string, object> d, string k) { double v; return double.TryParse(ModTools.Str(d, k), NumberStyles.Float, CultureInfo.InvariantCulture, out v) ? v : 0; }
        static string Day(string s) { DateTime d; return DateTime.TryParse(s, CultureInfo.InvariantCulture, DateTimeStyles.None, out d) ? d.ToString("g", CultureInfo.CurrentCulture) : s; }

        // -- profiles --
        void Profiles()
        {
            var a = Have("profiles"); if (a == null) return;
            foreach (var x in ModTools.Rows(a.R, "profiles"))
            {
                string id = ModTools.Str(x, "id"), name = ModTools.Str(x, "name"); if (id == "" && name == "Main") name = T.Get("sv.main");
                bool on = ModTools.True(x, "active"), save = ModTools.True(x, "has_save");
                var m = new List<Entry>();
                if (id != "") m.Add(new Entry(T.Get("sv.rename"), delegate { Sheets.Type(Shell, T.Get("sv.rename"), name, "", 32, T.Get("b.save"), delegate (string n) { W.Change("save_profiles.py", new[] { "rename", "--", id, n }, null, null); return true; }); }));
                if (on && save)
                {
                    m.Add(new Entry(T.Get("sv.copy"), delegate { New("copy", "sv.copy"); }));
                    m.Add(new Entry(T.Get("sv.backup"), BackUp));
                    m.Add(new Entry(T.Get("sv.plus"), Plus));
                }
                if (!on) m.Add(new Entry(T.Get("b.delete"), delegate { Shell.Ask(string.Format(T.Get("sv.delete"), name), T.Get("sv.delete.text"), T.Get("b.delete"), T.Get("b.cancel"), delegate { W.Change("save_profiles.py", new[] { "delete", "--", id }, null, null); }, null); }));
                Btn b = !on ? new Btn(T.Get("b.use"), Look2.Plain, delegate { W.Change("save_profiles.py", new[] { "switch", "--", id }, null, null); }) : save ? new Btn(T.Get("sv.edit"), Look2.Plain, delegate { SaveEdit.Open(Shell, null); }) : null;
                Value v = b == null ? null : new Buttons(b);
                side.Add(id == "" ? "main" : id, name, PageMods.Under(on ? T.Get("sv.now") : "", save ? Size(Num(x, "size")) : T.Get("sv.empty")), m.Count == 0 ? v : new WithMenu(v, delegate { return m; }));
            }
        }
        // A name, then a new save beside the others: an empty one (the game starts over in it) or a copy.
        void New(string what, string title)
        {
            Answer a; int n = 2; var names = new List<string>();
            if (last.TryGetValue("profiles", out a) && a.Ok) foreach (var x in ModTools.Rows(a.R, "profiles")) names.Add(ModTools.Str(x, "name").ToLowerInvariant());
            while (names.Contains(string.Format(T.Get("sv.name"), n).ToLowerInvariant())) n++;
            Sheets.Type(Shell, T.Get(title), string.Format(T.Get("sv.name"), n), "", 32, T.Get("b.make"), delegate (string s) { W.Change("save_profiles.py", new[] { what, "--", s }, null, null); return true; });
        }
        // New Game+: the events, and the rest when it is wanted, to be done again; the garage stays.
        public void Plus()
        {
            var p = new RowList(); var lic = new Switch(false); var lev = new Switch(false); Layer l = null;
            p.Add(T.Get("sv.plus.lic"), null, lic); p.Add(T.Get("sv.plus.lev"), null, lev);
            var go = new Btn(T.Get("sv.start"), Look2.Main, delegate
            {
                var args = new List<string> { "new-game-plus" }; if (lic.Value) args.Add("--licences"); if (lev.Value) args.Add("--levels");
                Shell.Close(l); W.Change("career_tool.py", args, delegate { A.Say(T.Get("sv.plus.done")); }, null);
            }) { HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 22, 10, 0) };
            var d = new StackPanel();
            var t = Ui.Label(T.Get("sv.plus.text"), 14.5, Ui.Dim); t.TextWrapping = TextWrapping.Wrap; t.TextTrimming = TextTrimming.None; t.Margin = new Thickness(12, 0, 12, 14);
            d.Children.Add(t); d.Children.Add(p); d.Children.Add(go);
            l = Shell.Sheet2(T.Get("sv.plus"), d, 620, -420, null);
        }

        // -- backups --
        // A name when the player wants one; without it the list has its date.
        void BackUp()
        {
            Sheets.Type(Shell, T.Get("sv.backup"), "", T.Get("on.name.of"), 40, T.Get("sv.backup"), delegate (string n)
            { W.Change("save_backup.py", new[] { "backup", "--reason", "by hand", "--name=" + n }, delegate { A.Say(T.Get("sv.backed")); }, null); return true; }, true);
        }
        void Backups()
        {
            var a = Have("backups"); if (a == null) return;
            var l = ModTools.Rows(a.R, "backups"); if (l.Count == 0) return;
            foreach (var x in l)
            {
                string zip = ModTools.Str(x, "zip"), day = Day(ModTools.Str(x, "made")), name = ModTools.Str(x, "called");
                var b = new Btn(T.Get("sv.restore"), Look2.Plain, delegate { Shell.Ask(string.Format(T.Get("sv.restore.ask"), day), T.Get("sv.restore.text"), T.Get("sv.restore"), T.Get("b.cancel"), delegate { W.Change("save_backup.py", new[] { "restore", zip }, delegate { A.Say(T.Get("sv.restored")); }, null); }, null); });
                side.Add(ModTools.Str(x, "name"), name == "" ? day : name, PageMods.Under(name == "" ? "" : day, Size(Num(x, "size"))), new WithMenu(new Buttons(b), delegate { return new[] { new Entry(T.Get("b.folder"), delegate { Files2.Show(zip); }) }; }));
            }
        }

        // -- from RPCS3, or out of a zip --
        // The release a title number belongs to: BCES00569 Europe, BCUS98114 US, BCJS30001 Japan, BCAS20108 Asia.
        public static string Region(string title)
        {
            string p = (title ?? "").Length >= 4 ? title.Substring(0, 4).ToUpperInvariant() : ""; char c = p.Length < 4 ? ' ' : p[2];
            return c == 'E' ? T.Get("r.eu") : c == 'U' ? T.Get("r.us") : c == 'J' ? T.Get("r.jp") : c == 'A' ? T.Get("r.asia") : title;
        }
        void Folder() { LookIn(Files2.Folder(Zip ? Path.GetDirectoryName(looked) : looked)); }
        void ChooseZip() { LookIn(Files2.One("Zip (*.zip)|*.zip")); }
        void LookIn(string d) { if (d == null) return; looked = d; last.Remove("import"); side.Again(); Read(); }
        void Import()
        {
            var a = Have("import"); if (a == null) return;
            var saves = new List<KeyValuePair<string, Dictionary<string, object>>>();
            if (a.R.ContainsKey("found")) foreach (var f in ModTools.Rows(a.R, "found")) foreach (var s in ModTools.Rows(f, "saves")) saves.Add(new KeyValuePair<string, Dictionary<string, object>>(ModTools.Str(f, "folder"), s));
            else foreach (var s in ModTools.Rows(a.R, "saves")) saves.Add(new KeyValuePair<string, Dictionary<string, object>>(ModTools.Str(a.R, "folder"), s));
            if (saves.Count == 0) { None(T.Get(Zip ? "sv.i.nozip" : "sv.i.none")); return; }
            int n = 0;
            foreach (var k in saves)
            {
                string from = k.Key; var s = k.Value; string fits = ModTools.Str(s, "fits"), title = ModTools.Str(s, "title"), user = ModTools.Str(s, "user"), day = Day(ModTools.Str(s, "played"));
                Action<bool> bring = delegate (bool anyway)
                {
                    string name = ModTools.Str(s, "name");               // the one its backup was given
                    var args = new List<string> { "bring", from, "--title", title, "--name=" + (name != "" ? name : T.Get(Zip ? "sv.i.zip" : "sv.i.name")) }; if (user != "") { args.Add("--user"); args.Add(user); } if (anyway) args.Add("--anyway");
                    W.Change("save_import.py", args, delegate { side.Open("profiles"); Read(); }, null);
                };
                Value v = fits != "yes" && fits != "maybe" ? (Value)new Word(fits == "title" ? string.Format(T.Get("sv.i.title.s"), Region(title)) : T.Get("sv.i." + fits + ".s"))
                        : new Buttons(new Btn(T.Get("sv.i.take"), Look2.Plain, delegate { if (fits == "yes") bring(false); else Shell.Ask(T.Get("sv.i.maybe"), T.Get("sv.i.maybe.text"), T.Get("sv.i.take"), T.Get("b.cancel"), delegate { bring(true); }, null); }));
                int cr = Js.Int(s, "credits", -1), lv = Js.Int(s, "aspec_level", -1); string ver = ModTools.Str(s, "version");
                side.Add("i" + n++, day == "" ? title : day, PageMods.Under(ModTools.True(s, "master_mod") ? "GT5 Master Mod" : ver, lv >= 0 ? "A-Spec " + lv : "", cr >= 0 ? Js.Money(cr) : ""), v);
            }
        }
    }
}
