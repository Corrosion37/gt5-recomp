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
            side = Side.OfPage("save", T.Get("tab.save")); Children.Add(side);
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
            if (part == "profiles" || part == "backups") W.Ask("save_look.py", new[] { part }, got);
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
            if (!a.Ok) { None(Failed(a)); return null; }
            return a;
        }
        void None(string text) { None(text, null); }
        void None(string text, Btn b) { side.List.Children.Add(new Nothing(text, b, "empty") { Margin = new Thickness(0, 40, 0, 0) }); }
        // Nothing is being changed here, so a save that isn't readable is what there is to say.
        static string Failed(Answer a) { return a.Why == "look" ? "" : a.Why == "game" || a.Why == "tool" || a.Why == "busy" || a.Why == "nosave" ? SaveWork.Line(a) : T.Get("sv.i.unread"); }
        public static string Size(double b) { return b < 1048576 ? Math.Max(1, Math.Round(b / 1024)).ToString("0", CultureInfo.CurrentCulture) + " " + T.Get("unit.kb") : (b / 1048576).ToString("0.#", CultureInfo.CurrentCulture) + " " + T.Get("unit.mb"); }
        static double Num(Dictionary<string, object> d, string k) { double v; return double.TryParse(ModTools.Str(d, k), NumberStyles.Float, CultureInfo.InvariantCulture, out v) ? v : 0; }
        static string Day(string s) { DateTime d; return DateTime.TryParse(s, CultureInfo.InvariantCulture, DateTimeStyles.None, out d) ? d.ToString("g", CultureInfo.CurrentCulture) : s; }

        // -- profiles: the one in the game as a card, the others below it --
        void Profiles()
        {
            var a = Have("profiles"); if (a == null) return;
            var all = ModTools.Rows(a.R, "profiles"); bool more = false;
            foreach (bool on in new[] { true, false })
                foreach (var x in all)
                {
                    if (ModTools.True(x, "active") != on) continue;
                    string id = ModTools.Str(x, "id"), name = ModTools.Str(x, "name"); if (id == "" && name == "Main") name = T.Get("sv.main");
                    bool save = ModTools.True(x, "has_save"); var m = new List<Entry>(); var k = SaveLook.Of(save ? Js.Sub(x, "look") : D("nosave"), A);
                    if (id != "") m.Add(new Entry(T.Get("sv.rename"), delegate { Sheets.Type(Shell, T.Get("sv.rename"), name, "", 32, T.Get("b.save"), delegate (string n) { W.Change("save_profiles.py", new[] { "rename", "--", id, n }, null, null); return true; }); }));
                    if (on && save) { m.Add(new Entry(T.Get("sv.copy"), delegate { New("copy", "sv.copy"); })); m.Add(new Entry(T.Get("sv.plus"), Plus)); m.Add(new Entry(T.Get("g.careercard"), delegate { CareerCard.Open(Shell); })); }
                    if (!on)
                    {
                        m.Add(new Entry(T.Get("b.delete"), delegate { Shell.Ask(string.Format(T.Get("sv.delete"), name), T.Get("sv.delete.text"), T.Get("b.delete"), T.Get("b.cancel"), delegate { W.Change("save_profiles.py", new[] { "delete", "--", id }, null, null); }, null); }));
                        if (!more) { side.Head(T.Get("sl.others")); more = true; }
                        var b = new Btn(T.Get("b.use"), Look2.Plain, delegate { W.Change("save_profiles.py", new[] { "switch", "--", id }, delegate { A.Say(string.Format(T.Get("sl.using"), name)); }, null); });
                        side.Add(new SaveRow(k, name, PageMods.Under(k.Line, k.Played.HasValue ? SaveLook.When(k.Played.Value) : ""), new WithMenu(new Buttons(b), delegate { return m; })) { Id = id == "" ? "main" : id });
                    }
                    else if (save && k.Ok) side.List.Children.Add(new SaveCard(k, A.S.Get("PS3_USER_NAME").Trim(), name, delegate { SaveEdit.Open(Shell, "cars"); }, Under(m)));
                    else if (save) side.Add(new SaveRow(k, name, k.Line, new WithMenu(new Buttons(new Btn(T.Get("sv.backup"), Look2.Plain, BackUp)), delegate { return m; })) { Id = "now" });
                    else side.List.Children.Add(Empty(name, id, m));
                }
        }
        static Dictionary<string, object> D(string why) { return new Dictionary<string, object> { { "why", why } }; }
        // What can be done with the save in the game.
        FrameworkElement Under(List<Entry> m)
        {
            var p = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center }; IconBtn dots = null;
            p.Children.Add(new CardBtn(T.Get("sv.backup"), BackUp) { Margin = new Thickness(0, 0, 10, 0) });
            p.Children.Add(new Btn(T.Get("sv.edit"), Look2.Light, delegate { SaveEdit.Open(Shell, null); }));
            dots = new IconBtn(Ui.Dots, T.Get("more"), 34, delegate { Rect r = Ui.Where(dots, Shell); Shell.OpenMenu(new Rect(r.Right - 220, r.Top, 220, r.Height), 220, m); }) { Margin = new Thickness(8, 0, 0, 0) };
            p.Children.Add(dots); return p;
        }
        // No save yet: the game makes one, or it comes from somewhere else.
        FrameworkElement Empty(string name, string id, List<Entry> m)
        {
            var g = new Grid { Height = 252 }; g.Children.Add(new Stage(null, new CornerRadius(10)) { Opacity = 0.55 });
            var p = new StackPanel { VerticalAlignment = VerticalAlignment.Center, HorizontalAlignment = HorizontalAlignment.Center };
            var t = Ui.Bold(id == "" ? T.Get("sl.nosave") : name, 20, Ui.Text); t.HorizontalAlignment = HorizontalAlignment.Center; p.Children.Add(t);
            var u = Ui.Label(T.Get("sl.nosave.text"), 14, Ui.Dim); u.HorizontalAlignment = HorizontalAlignment.Center; u.Margin = new Thickness(0, 6, 0, 18); p.Children.Add(u);
            p.Children.Add(new Btn(T.Get("sl.bring"), Look2.Plain, delegate { Open("import"); }) { HorizontalAlignment = HorizontalAlignment.Center }); g.Children.Add(p);
            return new Border { Child = g, CornerRadius = new CornerRadius(10), Margin = new Thickness(0, 0, 0, 6) };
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
        public void Plus() { NewCareer.Open(Shell); }

        // -- backups --
        // A name when the player wants one; without it the list has its date.
        void BackUp()
        {
            Sheets.Type(Shell, T.Get("sv.backup"), "", T.Get("on.name.of"), 40, T.Get("sv.backup"), delegate (string n)
            { W.Change("save_backup.py", new[] { "backup", "--reason", "by hand", "--name=" + n }, delegate { A.Say(T.Get("sv.backed")); }, null); return true; }, true);
        }
        // Why a backup was made, when it wasn't the player: the notes of save_backup.py's callers.
        static string Reason(string r)
        {
            foreach (var p in new[] { new[] { "before the save was edited", "edit" }, new[] { "before the prize cars", "edit" }, new[] { "before an imported", "import" }, new[] { "before restoring", "restore" }, new[] { "before installing", "mod" },
                                      new[] { "before removing", "mod" }, new[] { "before changing the game", "version" }, new[] { "before the save of", "sync" }, new[] { "before New Game+", "plus" }, new[] { "save profile", "deleted" } })
                if (r.StartsWith(p[0], StringComparison.Ordinal)) return T.Get("sl.r." + p[1]);
            return "";
        }
        void Backups()
        {
            var a = Have("backups"); if (a == null) return;
            var l = ModTools.Rows(a.R, "backups"); if (l.Count == 0) { None(T.Get("sl.nobackups"), new Btn(T.Get("sv.backup"), Look2.Plain, BackUp)); return; }
            foreach (var x in l)
            {
                string zip = ModTools.Str(x, "zip"), day = Day(ModTools.Str(x, "made")), name = ModTools.Str(x, "called"), why = Reason(ModTools.Str(x, "reason")); var k = SaveLook.Of(Js.Sub(x, "look"), A);
                DateTime made; string when = DateTime.TryParse(ModTools.Str(x, "made"), CultureInfo.InvariantCulture, DateTimeStyles.None, out made) ? SaveLook.When(made) : day;
                var b = new Btn(T.Get("sv.restore"), Look2.Plain, delegate { Shell.Ask(string.Format(T.Get("sv.restore.ask"), day), T.Get("sv.restore.text"), T.Get("sv.restore"), T.Get("b.cancel"), delegate { W.Change("save_backup.py", new[] { "restore", zip }, delegate { A.Say(T.Get("sv.restored")); side.Open("profiles"); Read(); }, null); }, null); });
                side.Add(new SaveRow(k, name != "" ? name : when, PageMods.Under(name != "" ? when : why, k.Line), new WithMenu(new Buttons(b), delegate
                {
                    return new[] { new Entry(T.Get("b.folder"), delegate { Files2.Show(zip); }), new Entry(T.Get("b.delete"), delegate { Shell.Ask(string.Format(T.Get("sv.delete"), name != "" ? name : day), null, T.Get("b.delete"), T.Get("b.cancel"), delegate { W.Change("save_backup.py", new[] { "delete", zip }, null, null); }, null); }) };
                })) { Id = ModTools.Str(x, "name") });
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
                string from = k.Key; var s = k.Value; string fits = ModTools.Str(s, "fits"), title = ModTools.Str(s, "title"), user = ModTools.Str(s, "user");
                Action<bool> bring = delegate (bool anyway)
                {
                    string name = ModTools.Str(s, "name");               // the one its backup was given
                    var args = new List<string> { "bring", from, "--title", title, "--name=" + (name != "" ? name : T.Get(Zip ? "sv.i.zip" : "sv.i.name")) }; if (user != "") { args.Add("--user"); args.Add(user); } if (anyway) args.Add("--anyway");
                    W.Change("save_import.py", args, delegate { side.Open("profiles"); Read(); }, null);
                };
                Value v = fits != "yes" && fits != "maybe" ? (Value)new Word(fits == "title" ? string.Format(T.Get("sv.i.title.s"), Region(title)) : T.Get("sv.i." + fits + ".s"))
                        : new Buttons(new Btn(T.Get("sv.i.take"), Look2.Plain, delegate { if (fits == "yes") bring(false); else Shell.Ask(T.Get("sv.i.maybe"), T.Get("sv.i.maybe.text"), T.Get("sv.i.take"), T.Get("b.cancel"), delegate { bring(true); }, null); }));
                string ver = ModTools.True(s, "master_mod") ? "GT5 Master Mod" : ModTools.Str(s, "version"), called = ModTools.Str(s, "name"); var look = SaveLook.Of(Js.Sub(s, "look"), A); DateTime at;
                string when = DateTime.TryParse(ModTools.Str(s, "played"), CultureInfo.InvariantCulture, DateTimeStyles.None, out at) ? string.Format(T.Get("sl.played"), SaveLook.When(at)) : Region(title);
                side.Add(new SaveRow(look, called != "" ? called : when, PageMods.Under(called != "" ? when : "", look.Ok ? look.Line : "", fits == "yes" && ver != "GT5 Master Mod" ? "" : ver), v) { Id = "i" + n++ });
            }
        }
    }
}
