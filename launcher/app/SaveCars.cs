// Edit save > Cars: the garage, the gifts, every car of the game with where it is had, and the used car dealer's next days.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text.RegularExpressions;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    // The six letters of a car or a ghost, out of what was typed or pasted: alone, after the word for "code", or the last word that can be one.
    static class Codes
    {
        public static string Of(string text)
        {
            text = (text ?? "").Trim();
            if (Regex.IsMatch(text, "^[A-Za-z]{6}$")) return text.ToUpperInvariant();
            var after = Regex.Matches(text, @"(?:\b(?:code|c[oó]digo|codice|код)\b|代码|代碼)\s*[:：]?\s*([A-Za-z]{6})(?![A-Za-z])", RegexOptions.IgnoreCase);
            if (after.Count > 0) return after[after.Count - 1].Groups[1].Value.ToUpperInvariant();
            var all = Regex.Matches(text, "(?<![A-Za-z])[A-Z]{6}(?![A-Za-z])");
            return all.Count == 0 ? null : all[all.Count - 1].Value;
        }
        // A line to type one in; take gets it once it can be one.
        public static void Ask(Shell s, string title, Action<string> take)
        {
            Sheets.Type(s, title, "", T.Get("sv.code"), 300, T.Get("b.add"), delegate (string t) { string c = Of(t); if (c == null) { s.Say(T.Get("sv.f.code")); return false; } take(c); return true; });
        }
    }

    // The orders of the garage and of the gifts. The one chosen last is kept beside the window's place (.gt5\launcher-lists.txt: "garage new").
    static class Orders
    {
        public static readonly string[] Garage = { "new", "name", "pp" }, Gifts = { "new", "name" };
        public static void Sort(List<Line> l, string by)
        {
            l.Sort(delegate (Line x, Line y)
            {
                int d = by == "name" ? string.Compare(x.By ?? x.Name, y.By ?? y.Name, StringComparison.CurrentCultureIgnoreCase) : by == "pp" ? y.Points.CompareTo(x.Points) : 0;
                return d != 0 ? d : y.Came.CompareTo(x.Came);
            });
        }
        static string FileOf(Paths p) { return Path.Combine(Path.GetDirectoryName(p.VersionFile), "launcher-lists.txt"); }
        static List<string> Lines(Paths p) { try { return new List<string>(File.ReadAllLines(FileOf(p))); } catch { return new List<string>(); } }
        public static string Of(Paths p, string list, string[] all)
        {
            foreach (string s in Lines(p)) { var w = s.Trim().Split(' '); if (w.Length == 2 && w[0] == list && Array.IndexOf(all, w[1]) >= 0) return w[1]; }
            return all[0];
        }
        public static void Keep(Paths p, string list, string by)
        {
            var l = Lines(p); l.RemoveAll(delegate (string s) { return s.Trim() == "" || s.StartsWith(list + " ", StringComparison.Ordinal); }); l.Add(list + " " + by);
            try { Directory.CreateDirectory(Path.GetDirectoryName(FileOf(p))); File.WriteAllLines(FileOf(p), l.ToArray()); } catch { }
        }
        // "3,7-900", as save_edit.py takes numbers. (One by one a full box of gifts is too long for a command line.)
        public static string Ids(IEnumerable<int> ids)
        {
            var n = new List<int>(new HashSet<int>(ids)); n.Sort(); var s = new System.Text.StringBuilder();
            for (int i = 0; i < n.Count; i++)
            {
                int from = n[i]; while (i + 1 < n.Count && n[i + 1] == n[i] + 1) i++;
                if (s.Length > 0) s.Append(','); s.Append(from.ToString(CultureInfo.InvariantCulture)); if (n[i] > from) s.Append('-').Append(n[i].ToString(CultureInfo.InvariantCulture));
            }
            return s.ToString();
        }
    }

    class CarsPart : SavePart
    {
        static readonly string[] Pages = { "garage", "gifts", "all", "used" };
        int page; bool missing; BigList list;                            // list: the garage or the gifts, where several can be selected
        const string File1 = "GT5 car (*.gt5car)|*.gt5car";

        protected override void Read()
        {
            A.Cars.Want(); list = null;
            if (page < 2) Ask("save_edit.py", new[] { "garage" }, delegate (Answer a) { if (page == 0) Garage(a.R); else Gifts(a.R); }, Not);
            else if (page == 2) Ask("save_tracker.py", new[] { "cars", "--lang", T.Lang == "zh" ? "zh" : "en" }, delegate (Answer a) { All(a.R); }, Not);
            else Ask("career_tool.py", new[] { "used-cars", "--days", "14" }, delegate (Answer a) { Used(a.R); }, Not);
        }
        void Not(Answer a) { Around(new Nothing(a.Why == "look" ? "" : SaveWork.Line(a), null), null, null); }
        // The four pages above, a button beside them.
        void Around(FrameworkElement e, FrameworkElement right, FrameworkElement under)
        {
            var seg = new Segments(Array.ConvertAll(Pages, delegate (string s) { return T.Get("sv.c." + s); }), page) { Width = 520 };
            seg.Changed += delegate (int i) { page = i; A.Later(delegate { if (!Here) return; Around(new Nothing("...", null), null, null); Read(); }); };
            var bar = new Bar(seg); var top = new DockPanel { Margin = new Thickness(0, 4, 0, 4) };
            if (right != null) { right.VerticalAlignment = VerticalAlignment.Center; if (!(right is Bar)) right.Margin = new Thickness(12, 0, 0, 10); DockPanel.SetDock(right, Dock.Right); top.Children.Add(right); }
            top.Children.Add(bar);
            var d = new DockPanel(); DockPanel.SetDock(top, Dock.Top); d.Children.Add(top);
            if (under != null) { DockPanel.SetDock(under, Dock.Top); d.Children.Add(under); }
            d.Children.Add(e); bool keys = S.Current is Bar; Put(d);
            if (keys) S.Put(bar, S.ByKeys);
        }
        // A button that opens a small menu under it.
        Btn Menu(string text, Func<IList<Entry>> items)
        {
            Btn b = null; b = new Btn(text, Look2.Plain, delegate { Rect r = Ui.Where(b, S); S.OpenMenu(new Rect(r.Right - 220, r.Top, 220, r.Height), 220, items()); }); return b;
        }

        // -- the garage and the gifts: their order, and several at once --
        public override bool Back() { return list != null && list.EndSelecting(); }
        // The table with its order beside the search; while lines are selected, what can be done with them stands there.
        Table Many(string name, string[] orders, List<Line> lines, Action<List<Line>, int> remove)
        {
            var by = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(12, 0, 0, 0) }; var t = new Table(by); list = t.List;
            string now = Orders.Of(A.P, name, orders); Btn gone = null; bool was = true;
            Action all = delegate { t.List.SelectAll(); }, end = delegate { t.List.EndSelecting(); }, ask = delegate { var l = t.List.Selected.Of(t.List.Lines); if (l.Count > 0) remove(l, t.List.Selected.Count(t.List.Lines)); };
            Func<string> words = delegate { return T.Get("b.remove") + " (" + t.List.Selected.Count(t.List.Lines).ToString("N0", CultureInfo.CurrentCulture) + ")"; };
            Action show = delegate
            {
                bool on = t.List.Selected.Shown;
                if (on != was)
                {
                    bool here = S.Current != null && by.IsAncestorOf(S.Current); was = on; by.Children.Clear();
                    if (on)
                    {
                        by.Children.Add(new Btn(T.Get("b.cancel"), Look2.Text, end) { Height = 38 });
                        by.Children.Add(new Btn(T.Get("sv.c.selall"), Look2.Plain, all) { Height = 38, Margin = new Thickness(8, 0, 8, 0) });
                        by.Children.Add(gone = new Btn("", Look2.Main, ask) { Height = 38 });
                    }
                    else
                    {
                        var d = new Drop(Array.ConvertAll(orders, delegate (string o) { return T.Get("sv.o." + o); }), Array.IndexOf(orders, now), "") { Width = 170 };
                        d.Changed += delegate (int i) { now = orders[i]; if (!A.Look || A.Writes) Orders.Keep(A.P, name, now); Orders.Sort(lines, now); t.List.Set(lines); t.List.Top(); };
                        by.Children.Add(new Bar(d) { Margin = new Thickness(0) });
                    }
                    if (here) S.Put(t.List, S.ByKeys);
                }
                if (on) { gone.Words = words(); gone.Active = t.List.Selected.Of(t.List.Lines).Count > 0; }
            };
            t.List.Many = delegate
            {
                var m = new List<Entry>(); if (t.List.Selected.Of(t.List.Lines).Count > 0) m.Add(new Entry(words(), ask));
                m.Add(new Entry(T.Get("sv.c.selall"), all)); m.Add(new Entry(T.Get("b.cancel"), end)); return m;
            };
            t.List.Chosen += show; show(); Orders.Sort(lines, now); t.List.Set(lines); return t;
        }
        // In the menu of a line: it is the first one selected, the others follow.
        Entry Select(Line x) { return new Entry(T.Get("sv.c.select"), delegate { list.Flip(list.Shown.IndexOf(x)); }); }

        // Most names carry the year themselves ('78).
        static readonly System.Text.RegularExpressions.Regex HasYear = new System.Text.RegularExpressions.Regex(@"['\u2018\u2019]\d\d(?!\d)|(?<!\d)(19|20)\d\d(?!\d)");
        public static string Year(string name, int year) { return year <= 0 || HasYear.IsMatch(name) ? "" : year.ToString(CultureInfo.InvariantCulture); }

        // -- the garage --
        void Garage(Dictionary<string, object> r)
        {
            var l = new List<Line>();
            foreach (var c in ModTools.Rows(r, "cars"))
            {
                string name = Text(c, "name"); if (name == "") name = Text(c, "name_jp"); if (name == "") name = Text(c, "code"); int year = Js.Int(c, "year", 0), pp = Js.Int(c, "pp", 0);
                l.Add(new Line { Id = Text(c, "id"), Car = A.Cars.LabelOf(Js.Int(c, "code", 0)), Colour = Js.Int(c, "colour", -1), Name = name, More = PageMods.Under(Year(name, year), ModTools.True(c, "in_use") ? T.Get("sv.c.driving") : ""), Right = pp > 0 ? pp + " PP" : "", Tag = c,
                                 Came = Js.Int(c, "id", 0), Points = pp, Stays = ModTools.True(c, "in_use") || ModTools.True(c, "friend") });
            }
            // The driven one and one lent online have no box: they can't go. The numbers of the garage are the order the cars came in.
            var t = Many("garage", Orders.Garage, l, delegate (List<Line> some, int n)
            {
                S.Ask(n == 1 ? string.Format(T.Get("sure.remove"), some[0].Name) : string.Format(T.Get("sv.c.some"), n), T.Get("sv.c.remove.text"), T.Get("b.remove"), T.Get("b.cancel"), delegate
                {
                    Change("save_edit.py", new[] { "remove-car", "--ids", Orders.Ids(some.ConvertAll(delegate (Line x) { return x.Came; })) }, delegate (Answer a)
                    {
                        foreach (var x in ModTools.Rows(a.R, "left")) { S.Say(T.Get(Text(x, "why") == "last" ? "sv.f.last" : "sv.f.in_use")); break; }
                    });
                }, null);
            });
            t.List.Not = delegate { S.Say(T.Get("sv.f.in_use")); };
            t.List.Menu = delegate (Line x)
            {
                string id = x.Id, name = x.Name;
                var m = new List<Entry>
                {
                    new Entry(T.Get("sv.c.paint"), delegate { Paint(id, name); }),
                    new Entry(T.Get("b.share"), delegate { Send(id, name, false); }),
                    new Entry(T.Get("sv.c.give"), delegate { S.Ask(string.Format(T.Get("sv.c.give.ask"), name), T.Get("sv.c.give.text"), T.Get("sv.c.give"), T.Get("b.cancel"), delegate { Send(id, name, true); }, null); }),
                    new Entry(T.Get("rm.save"), delegate { string f = Files2.Save(File1, "GT5 car " + Clean(name) + ".gt5car"); if (f != null) A.Saves.Ask("car_share.py", new[] { "export", id, f }, delegate (Answer a) { S.Say(a.Ok ? T.Get("sv.saved") : SaveWork.Line(a)); }); }),
                    new Entry(T.Get("b.remove"), delegate { S.Ask(string.Format(T.Get("sure.remove"), name), T.Get("sv.c.remove.text"), T.Get("b.remove"), T.Get("b.cancel"), delegate { Change("save_edit.py", new[] { "remove-car", "--id", id }, null); }, null); }),
                };
                if (!x.Stays) m.Add(Select(x)); return m;
            };
            t.List.Pick += One;
            Around(l.Count == 0 ? (FrameworkElement)new Nothing(T.Get("sv.c.none"), null) : t, Menu(T.Get("b.add"), delegate
            {
                return new[] { new Entry(T.Get("sv.code"), delegate { Codes.Ask(S, T.Get("sv.c.add"), delegate (string c) { Take(new[] { "download", c }, false); }); }),
                               new Entry(T.Get("rm.load"), delegate { string f = Files2.One(File1); if (f != null) Take(new[] { "import", f }, false); }) };
            }), null);
        }
        // One car: the picture the game drew of it, what it is, and what can be done with it.
        void One(Line x)
        {
            var c = (Dictionary<string, object>)x.Tag; Layer l = null; string id = x.Id, name = x.Name; int year = Js.Int(c, "year", 0), kg = Js.Int(c, "mass", 0), pp = Js.Int(c, "pp", 0); long m; long.TryParse(Text(c, "odometer"), out m);
            var facts = new StackPanel { Margin = new Thickness(26, 0, 0, 0), VerticalAlignment = VerticalAlignment.Center };
            Action<string, string> fact = delegate (string label, string v)
            {
                if (v == "") return; var row = new DockPanel { Height = 38 }; var k = Ui.Bold(v, 14.5, Ui.Text); DockPanel.SetDock(k, Dock.Right); row.Children.Add(k); row.Children.Add(Ui.Label(label, 14, Ui.Dim));
                if (facts.Children.Count > 0) facts.Children.Add(new Border { Height = 1, Background = Ui.Line }); facts.Children.Add(row);
            };
            fact(T.Get("sl.pp"), pp > 0 ? pp.ToString(CultureInfo.CurrentCulture) : ""); fact(T.Get("sl.weight"), kg > 0 ? kg.ToString("N0", CultureInfo.CurrentCulture) + " " + T.Get("sl.kg") : ""); fact(T.Get("rm.drive"), Text(c, "drive"));
            fact(T.Get("sl.year"), year > 0 ? year.ToString(CultureInfo.InvariantCulture) : ""); fact(T.Get("sl.driven"), Career.Distance(Math.Max(0, m) / 1000, A.S.Get("GT5_UNIT_SPEED")));
            DateTime got; if (DateTime.TryParse(Text(c, "got"), CultureInfo.InvariantCulture, DateTimeStyles.None, out got)) fact(T.Get("sl.since"), got.ToString("d", CultureInfo.CurrentCulture));
            var stage = new Grid { Width = 448, Height = 252 }; stage.Children.Add(new Stage(null, new CornerRadius(8)));
            var up = new DockPanel(); DockPanel.SetDock(stage, Dock.Left); up.Children.Add(stage); up.Children.Add(facts);
            IconBtn dots = null; Action<Action> then = delegate (Action a) { S.Close(l); a(); };
            dots = new IconBtn(Ui.Dots, T.Get("more"), 34, delegate
            {
                Rect r = Ui.Where(dots, S); var some = new List<Entry>(); var all = list.Menu(x); for (int i = 2; i < 5 && i < all.Count; i++) { var e = all[i]; some.Add(new Entry(e.Name, delegate { then(e.Do); })); }
                S.OpenMenu(new Rect(r.Right - 220, r.Top, 220, r.Height), 220, some);
            }) { Margin = new Thickness(8, 0, -6, 0) };
            var b = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 20, 0, 0) };
            b.Children.Add(new Btn(T.Get("b.share"), Look2.Plain, delegate { then(delegate { Send(id, name, false); }); }) { Margin = new Thickness(0, 0, 10, 0) }); b.Children.Add(new Btn(T.Get("sv.c.paint"), Look2.Plain, delegate { then(delegate { Paint(id, name); }); })); b.Children.Add(dots);
            var p = new StackPanel(); p.Children.Add(up); p.Children.Add(b); l = S.Sheet2(name, p, 800, -470, null);
            A.Saves.Ask("career_card.py", new[] { "picture", "--id", id }, delegate (Answer a) { var pic = a.Ok ? SaveLook.Picture(Text(a.R, "picture")) : null; if (pic == null) return; stage.Children.Clear(); stage.Children.Add(new Stage(pic, new CornerRadius(8))); });
        }
        static string Clean(string s) { return Regex.Replace(s, "[\\\\/:*?\"<>|]", "").Trim(); }
        void Send(string id, string name, bool give)
        {
            Action<Answer> ok = delegate (Answer a)
            {
                string code = Text(a.R, "code"); if (Here && give) Read();
                if (give && !ModTools.True(a.R, "given")) S.Say(T.Get("sv.c.kept"));
                Sheets.Code(S, name, code, string.Format(T.Get("sv.c.line"), name, code));
            };
            if (give) A.Saves.Change("car_share.py", new[] { "upload", id, "--give" }, ok, null);
            else A.Saves.Ask("car_share.py", new[] { "upload", id }, delegate (Answer a) { if (a.Ok) ok(a); else if (a.Why != "look") S.Say(SaveWork.Line(a)); });
        }
        void Take(string[] what, bool again)
        {
            var l = new List<string>(what); if (again) l.Add("--again");
            A.Saves.Change("car_share.py", l, delegate (Answer a) { S.Say(string.Format(T.Get("sv.c.added"), Text(Js.Sub(a.R, "car"), "name"))); if (Here) Read(); }, null, delegate (Answer a)
            {
                if (a.Why != "again") return false;
                S.Ask(T.Get("sv.f.again"), null, T.Get("sv.c.again"), T.Get("b.cancel"), delegate { Take(what, true); }, null); return true;
            });
        }
        void Paint(string id, string name)
        {
            A.Saves.Ask("save_edit.py", new[] { "colours", "--id", id }, delegate (Answer a)
            {
                if (!Here) return;
                if (!a.Ok) { if (a.Why != "look") S.Say(SaveWork.Line(a)); return; }
                if (!ModTools.True(a.R, "listed")) { S.Say(T.Get(ModTools.True(a.R, "list") ? "sv.c.nocolours" : "trk.nodata")); return; }
                int now = Js.Int(a.R, "colour", -1); var l = new List<Line>(); Layer sheet = null; var list = new BigList();
                foreach (var c in ModTools.Rows(a.R, "colours")) { int n = Js.Int(c, "n", 0); string s = Text(c, "name"); l.Add(new Line { Id = n.ToString(CultureInfo.InvariantCulture), Name = s == "" ? (n + 1).ToString(CultureInfo.CurrentCulture) : s, Right = n == now ? T.Get("sv.now") : "" }); }
                list.Set(l);
                list.Pick += delegate (Line x) { S.Close(sheet); if (x.Id != now.ToString(CultureInfo.InvariantCulture)) Change("save_edit.py", new[] { "set-colour", "--id", id, "--colour", x.Id }, null); };
                sheet = S.Sheet2(name, list, 560, Math.Min(560, 130 + l.Count * 44), null);
            });
        }

        // -- the gifts --
        class Gift { public string Name, Kind, Key; public readonly List<int> Ids = new List<int>(); }
        void Gifts(Dictionary<string, object> r)
        {
            var by = new Dictionary<string, Gift>(); var order = new List<Gift>();
            foreach (var g in ModTools.Rows(r, "gifts"))
            {
                string kind = Text(g, "kind"), key = kind == "car" ? Text(g, "code") : kind == "horn" ? Text(g, "horn") : Text(g, "name"); Gift x;
                if (!by.TryGetValue(kind + "|" + key, out x))
                {
                    x = new Gift { Kind = kind, Key = key, Name = kind == "car" ? A.Cars.Name(key) : kind == "horn" ? string.Format(T.Get("sv.g.horn"), key) : key == "" ? T.Get("sv.c.gifts") : key };
                    by[kind + "|" + key] = x; order.Add(x);
                }
                x.Ids.Add(Js.Int(g, "id", 0));
            }
            // A new gift gets the next number: a line is as new as the last one it stands for.
            var l = new List<Line>(); int horn;
            foreach (var x in order) l.Add(new Line { Id = x.Kind + "|" + x.Key, Name = x.Name, More = x.Kind == "paint" ? T.Get("sv.g.paint") : "", Right = x.Ids.Count > 1 ? "\u00d7 " + x.Ids.Count : "", Plain = x.Kind == "other", Tag = x,
                                                      Stays = x.Kind == "other", Count = x.Ids.Count, Came = Max(x.Ids), By = x.Kind == "horn" && int.TryParse(x.Key, out horn) ? string.Format(T.Get("sv.g.horn"), horn.ToString("000")) : null });
            var t = Many("gifts", Orders.Gifts, l, delegate (List<Line> some, int n)
            {
                string what = some.Count > 1 ? string.Format(T.Get("sv.g.some"), n) : string.Format(T.Get("sure.remove"), some[0].Name + (n > 1 ? " \u00d7 " + n : "")); var ids = new List<int>(); foreach (var x in some) ids.AddRange(((Gift)x.Tag).Ids);
                S.Ask(what, T.Get("sv.c.remove.text"), T.Get("b.remove"), T.Get("b.cancel"), delegate { Change("save_edit.py", new[] { "remove-gift", "--ids", Orders.Ids(ids) }, null); }, null);
            });
            t.List.Menu = delegate (Line line)
            {
                var x = (Gift)line.Tag; var m = new List<Entry>();
                m.Add(new Entry(T.Get("sv.g.more"), delegate { Change("save_edit.py", x.Kind == "paint" ? new[] { "add-paint", "--gift", "" + x.Ids[0] } : x.Kind == "car" ? new[] { "add-car", "--label", x.Key } : new[] { "add-horn", "--horn", x.Key }, null); }));
                m.Add(new Entry(T.Get("b.remove"), delegate { Change("save_edit.py", new[] { "remove-gift", "--id", "" + x.Ids[x.Ids.Count - 1] }, null); }));
                if (x.Ids.Count > 1) m.Add(new Entry(T.Get("sv.g.none"), delegate { S.Ask(string.Format(T.Get("sure.remove"), x.Name + " \u00d7 " + x.Ids.Count), null, T.Get("b.remove"), T.Get("b.cancel"), delegate { Change("save_edit.py", new[] { "remove-gift", "--ids", Orders.Ids(x.Ids) }, null); }, null); }));
                m.Add(Select(line)); return m;
            };
            t.List.Pick += delegate (Line x) { if (!x.Plain) t.List.OpenMenu(); };
            var keep = new RowList { Margin = new Thickness(12, 0, 12, 8) }; var sw = new Switch(ModTools.True(r, "keep_paint"));
            sw.Changed += delegate (bool on) { Change("save_edit.py", new[] { "keep-paint", on ? "--on" : "--off" }, null); };
            keep.Add(T.Get("sv.g.keep"), null, sw);
            Around(l.Count == 0 ? (FrameworkElement)new Grid() : t, Menu(T.Get("b.add"), delegate { return new[] { new Entry(T.Get("sv.g.car"), PickCar), new Entry(T.Get("sv.g.ahorn"), PickHorn) }; }), keep);
        }
        static int Max(List<int> l) { int m = 0; foreach (int i in l) m = Math.Max(m, i); return m; }
        void PickCar()
        {
            A.Saves.Ask("save_edit.py", new[] { "cars" }, delegate (Answer a)
            {
                if (!Here) return;
                if (!a.Ok) { if (a.Why != "look") S.Say(SaveWork.Line(a)); return; }
                var t = new Table(); var l = new List<Line>(); Layer sheet = null;
                foreach (var c in ModTools.Rows(a.R, "cars")) { string label = Text(c, "label"); var car = A.Cars.Of(label); l.Add(car != null ? Cars.LineOf(car) : new Line { Id = label, Name = Cars.Nice(label), Find = Cars.Nice(label) + " " + label }); }
                l.Sort(delegate (Line x, Line y) { return string.Compare(x.Name, y.Name, StringComparison.CurrentCultureIgnoreCase); });
                t.List.Set(l); t.List.Pick += delegate (Line x) { S.Close(sheet); Gift1(x.Id, x.Name); };
                sheet = S.Sheet2(T.Get("sv.g.car"), t, 900, 600, null);
            });
        }
        void Gift1(string label, string name) { Change("save_edit.py", new[] { "add-car", "--label", label }, delegate { S.Say(string.Format(T.Get("sv.g.added"), name)); }); }
        void PickHorn()
        {
            var list = new Table(); var l = new List<Line>(); Layer sheet = null;
            for (int i = 1; i <= 278; i++) l.Add(new Line { Id = i.ToString(CultureInfo.InvariantCulture), Name = string.Format(T.Get("sv.g.horn"), i) });
            list.List.Set(l); list.List.Pick += delegate (Line x) { S.Close(sheet); Change("save_edit.py", new[] { "add-horn", "--horn", x.Id }, delegate { S.Say(string.Format(T.Get("sv.g.added"), x.Name)); }); };
            sheet = S.Sheet2(T.Get("sv.g.ahorn"), list, 560, 560, null);
        }

        // -- every car, and how to get it --
        void All(Dictionary<string, object> r)
        {
            int days = Js.Int(r, "days", 0); var t = new Table(); var l = new List<Line>();
            foreach (var c in ModTools.Rows(r, "cars"))
            {
                bool have = Js.Int(c, "have", 0) > 0; if (missing && have) continue;
                string label = Text(c, "label"), name = Text(c, "name"), maker = Text(c, "maker_name"); int year = Js.Int(c, "year", 0); if (name == "") name = A.Cars.Name(label);
                string how = ""; foreach (var w in ModTools.Rows(c, "ways")) how += " " + Way(w, days);
                l.Add(new Line { Id = label == "" ? Text(c, "code") : label, Car = label == "" ? null : label, Name = name, More = PageMods.Under(maker, Year(name, year)), Right = have ? T.Get("sv.c.have") : "", Tag = c,
                                 Find = name + " " + maker + " " + year + " " + label.Replace('_', ' ') + " " + Text(c, "kind") + how });
            }
            t.List.Set(l); t.List.Pick += delegate (Line x) { Ways(x, days); };
            var seg = new Segments(new[] { T.Get("hdp.only.all"), T.Get("sv.c.missing") }, missing ? 1 : 0) { Width = 200 };
            seg.Changed += delegate (int i) { missing = i == 1; A.Later(delegate { if (Here && page == 2) All(r); }); };
            Around(t, new Bar(seg), null);
        }
        void Ways(Line x, int days)
        {
            var c = (Dictionary<string, object>)x.Tag; string label = Text(c, "label"); var p = new StackPanel(); Layer l = null;
            var ways = ModTools.Rows(c, "ways");
            if (ways.Count == 0) p.Children.Add(Say(T.Get("sv.w.none")));
            foreach (var w in ways) p.Children.Add(Say(Way(w, days)));
            if (label != "") p.Children.Add(new Btn(T.Get("sv.c.gift"), Look2.Main, delegate { S.Close(l); Gift1(label, x.Name); }) { HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 22, 0, 0) });
            l = S.Sheet2(x.Name, new Scroll(p), 620, -520, null);
        }
        static TextBlock Say(string s) { var t = Ui.Label(s, 15, Ui.Text); t.TextWrapping = TextWrapping.Wrap; t.TextTrimming = TextTrimming.None; t.Margin = new Thickness(0, 4, 0, 6); return t; }
        static string Cat(int i) { return i >= 0 && i <= 5 ? T.Get("col.cat" + i) : ""; }
        static string Medal(Dictionary<string, object> w) { int m = Js.Int(w, "medal", -1); return m >= 0 && m <= 2 ? T.Get("sv.m." + LicencePart.Results[3 - m]) : ""; }
        // One way to get a car, as save_tracker.py tells it.
        static string Way(Dictionary<string, object> w, int days)
        {
            string how = Text(w, "how"), t; int level = Js.Int(w, "level", 0), ev = Js.Int(w, "event", 0), part = Js.Int(w, "part", 0);
            Func<string, object[], string> f = delegate (string k, object[] a) { return string.Format(T.Get("sv.w." + k), a); };
            switch (how)
            {
                case "dealer": return level > 0 ? f("dealer.lv", new object[] { level }) : T.Get("sv.w.dealer");
                case "used":
                    if (Text(w, "next") == "") return f("used.later", new object[] { days });
                    int n = Js.Int(w, "next", 0);
                    return PageMods.Under(T.Get("sv.c.used") + ": " + When(n), Km(w), ModTools.True(w, "sold") ? T.Get("sv.u.sold") : Js.Money(Js.Int(w, "price", 0)));
                case "voucher": case "dlc": return T.Get("sv.w." + how);
                case "gift":
                    var by = new List<string>(); foreach (var b in ModTools.Rows(w, "by")) by.Add(Way(b, days));
                    return T.Get("sv.w.gift") + (by.Count > 0 ? ": " + string.Join(", ", by.ToArray()) : "");
            }
            switch (Text(w, "kind"))
            {
                case "alevel": t = "A-Spec " + level; break;
                case "blevel": t = "B-Spec " + level; break;
                case "aspec": t = f("event", new object[] { "A-Spec", Cat(Js.Int(w, "cat", -1)), ev }); break;
                case "bspec": t = f("event", new object[] { "B-Spec", Cat(Js.Int(w, "cat", -1)), ev }); break;
                case "aclear": t = f("clear", new object[] { "A-Spec", Cat(Js.Int(w, "cat", -1)) }); break;
                case "bclear": t = f("clear", new object[] { "B-Spec", Cat(Js.Int(w, "cat", -1)) }); break;
                case "licence": int li = Js.Int(w, "lic", -1); t = string.Format(T.Get("sv.licence"), li >= 0 && li < 6 ? new[] { "B", "A", "IC", "IB", "IA", "S" }[li] : "") + ": " + Medal(w); break;
                case "special": t = T.Get("col.sp" + ev) + (part > 0 ? " " + part : "") + ": " + Medal(w); break;
                case "academy": t = "GT Academy"; break;
                case "update": t = T.Get("sv.w.update"); break;
                default: t = T.Get("sv.w.other"); break;
            }
            return ModTools.True(w, "had") ? PageMods.Under(t, T.Get("sea.got")) : t;
        }
        static string When(int n) { return n == 0 ? T.Get("sv.u.today") : n == 1 ? T.Get("sv.u.tomorrow") : string.Format(T.Get("sv.u.days"), n); }
        static string Km(Dictionary<string, object> c) { return Js.Int(c, "km", 0).ToString("N0", CultureInfo.CurrentCulture) + " " + T.Get("unit.km"); }

        // -- the used cars: today's, then what comes in the days after --
        void Used(Dictionary<string, object> r)
        {
            var t = new Table(); var l = new List<Line>();
            foreach (var d in ModTools.Rows(r, "days"))
            {
                int n = Js.Int(d, "in", 0); bool head = false;
                foreach (var c in ModTools.Rows(d, "cars"))
                {
                    if (n > 0 && !ModTools.True(c, "arrives")) continue;
                    if (!head) { l.Add(new Line { Head = true, Id = "d" + n, Name = When(n) }); head = true; }
                    string label = Text(c, "label"), name = A.Cars.Of(label) != null ? A.Cars.Name(label) : Text(c, "name");
                    l.Add(new Line { Id = n + "|" + label, Car = label == "" ? null : label, Name = name, More = Km(c), Right = ModTools.True(c, "sold") ? T.Get("sv.u.sold") : Js.Money(Js.Int(c, "price", 0)), Find = name + " " + label.Replace('_', ' ') });
                }
            }
            t.List.Set(l);
            Around(t, new Btn(T.Get("sv.u.next"), Look2.Plain, delegate { Change("career_tool.py", new[] { "next-day", "--days", "1" }, null); }), null);
        }
    }
}
