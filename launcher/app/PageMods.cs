// Mods: every one of the port's own as a card (Gallery.cs), what others made to download, and what is installed, with switches.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;

namespace Gt5Launcher
{
    class PageMods : Page
    {
        Side side; string looked = "";
        Mods M { get { return A.Mods; } }

        public override void Shown()
        {
            if (side == null) Make();
            M.Ask(); M.AskMaster();
            side.Open(side.At != "" ? side.At : "all");
        }
        public override void Refresh() { if (side != null && side.At != "") { Fresh(); if (Shell.At == "mods") M.Ask(); } }
        public override Stop First() { return side == null ? null : side.First(); }
        public override bool Back() { return side.Back(); }
        public Side Side { get { return side; } }

        void Make()
        {
            side = Side.OfPage(); Children.Add(side);
            side.Part("all", T.Get("g.all")); foreach (string p in Gallery.Pages) side.Part(p, T.Get("g.p." + p));
            side.AtLeft(new Border { Height = 18 });
            foreach (string p in new[] { "browse", "installed" }) side.Part(p, T.Get("m." + p));
            side.Fill = delegate (string id) { if (id == "installed") Installed(); else if (id == "browse") Browse(); else Cards(id); };
            side.Top = Top;
            M.Changed += delegate { if (Shell != null && Shell.PageOf("mods") == this && side.At != "") Fresh(); };
        }
        FrameworkElement Top(string id)
        {
            var d = new DockPanel { Margin = new Thickness(12, 4, 12, 14) };
            if (id == "installed")
            {
                var b = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 0, -1.5, 0) };
                b.Children.Add(new Btn(T.Get("mk.sets"), Look2.Plain, delegate { ModSets.Open(Shell); }) { Margin = new Thickness(0, 0, 10, 0) }); b.Children.Add(new Btn(T.Get("m.add"), Look2.Plain, M.Add));
                d.Children.Add(b); return d;
            }
            if (id == "browse") { M.AskIndex(); M.AskPatches(); }
            var find = new Field(looked, T.Get("search"), 60);
            find.Typed += delegate (string s) { looked = s; side.Again(); };
            d.Children.Add(find);
            return d;
        }
        public static string Under(params string[] parts) { var l = new List<string>(); foreach (string p in parts) if (!string.IsNullOrEmpty(p)) l.Add(p); return string.Join("  ·  ", l.ToArray()); }

        // -- the cards --
        List<CardBox> boxes = new List<CardBox>();
        void Cards(string id)
        {
            var was = Shell == null ? null : Shell.Current as CardBox; boxes = new List<CardBox>();
            var l = Gallery.Of(A, id, looked); bool heads = id == "all" && looked.Trim() == "";
            if (l.Count == 0) { var t = Ui.Label(T.Get("search.none"), 15, Ui.Dim); t.Margin = new Thickness(0, 24, 0, 0); side.List.Children.Add(t); return; }
            string page = null; UniformGrid g = null;
            foreach (var c in l)
            {
                if (g == null || (heads && c.Page != page)) { if (heads) side.Head(T.Get("g.p." + c.Page)); page = c.Page; g = new UniformGrid { Columns = 3, Margin = new Thickness(0, 4, 0, 0) }; side.List.Children.Add(g); }
                var b = new CardBox(this, c, Fresh); g.Children.Add(b); boxes.Add(b);
            }
            if (was != null) { var back = boxes.Find(delegate (CardBox b) { return b.C == was.C; }); if (back != null) { Shell.Settle(); Shell.Put(back, Shell.ByKeys); } }
        }
        // Everything as it is now. Cards stay where they are unless another one has come.
        void Fresh()
        {
            if (side.At == "browse" || side.At == "installed") { side.Again(); return; }
            var l = Gallery.Of(A, side.At, looked);
            if (l.Count == boxes.Count && boxes.TrueForAll(delegate (CardBox b) { return l.Contains(b.C); })) foreach (var b in boxes) b.Fresh(); else side.Again();
        }

        // -- installed --
        void Installed()
        {
            string ver, game = M.GameModName(out ver);
            if (game != "")
            {
                bool master = game == "GT5 Master Mod";
                Value v = master && M.MasterIsNewer ? new Buttons(new Btn(T.Get("b.update"), Look2.Plain, M.GetMaster)) : null;
                side.Add("game", game, Under(master && M.MasterHere != "" ? M.MasterHere : ver), new WithMenu(v, delegate { return new[] { new Entry(T.Get("b.remove"), delegate { Sure(game, T.Get("mod.ask.remove.text"), delegate { M.GameMod(null, null); }); }) }; }));
                if (master)
                {
                    string cam = M.DebugCamera, snd = M.Sounds;
                    if (cam != "") { var s = new Switch(cam == "on"); s.Changed += M.SetDebugCamera; side.Add("cam", T.Get("m.debugcam"), "GT5 Master Mod", s); }
                    if (snd == "on" || snd == "off") { var s = new Switch(snd == "on"); s.Changed += M.SetSounds; side.Add("sound", "GT5 Sound Mod", null, s); }
                }
            }
            var l = M.List();
            for (int i = 0; i < l.Count; i++) One(l[i], i, l.Count);
            var packs = M.Packs();
            if (packs.Count > 0) side.Head(T.Get("m.textures"));
            foreach (var p in packs)
            {
                string name = p.Key; bool on = p.Value; var s = new Switch(on);
                s.Changed += delegate (bool now) { on = now; M.SetPack(name, now); };
                side.Add("tex " + name, name, null, new WithMenu(s, delegate { return new[] { new Entry(T.Get("b.folder"), delegate { A.OpenFolder(System.IO.Path.Combine(M.Textures(on ? "replace" : "off"), name)); }), new Entry(T.Get("b.remove"), delegate { Sure(name, null, delegate { M.RemovePack(name, on); }); }) }; }));
            }
            var themes = M.Themes();
            if (themes.Count > 0) side.Head(T.Get("m.themes"));
            foreach (string t in themes) { string name = t; side.Add("theme " + name, name, null, new WithMenu(null, delegate { return new[] { new Entry(T.Get("b.remove"), delegate { Sure(name, null, delegate { M.RemoveTheme(name); }); }) }; })); }
            side.Add("again", T.Get("mk.again"), T.Get("mk.again.u"), new Buttons(new Btn(T.Get("b.build"), Look2.Plain, M.Build)));
        }
        void Sure(string what, string text, Action yes) { Shell.Ask(string.Format(T.Get("sure.remove"), what), text, T.Get("b.remove"), T.Get("b.cancel"), yes, null); }

        void One(ModInfo m, int i, int n)
        {
            string under = Under(m.Version, m.Source == "rpcs3" ? "RPCS3" : "", m.Author, M.Broken(m) ? T.Get("m.broken") : !M.Fits(m) ? T.Get("m.other") : "");
            Value v;
            if (M.NeedsBuild(m)) v = new Buttons(new Btn(T.Get("b.build"), Look2.Plain, M.Build));
            else { var s = new Switch(M.IsOn(m)); s.Changed += delegate (bool on) { M.Set(m, on); }; v = s; }
            side.Add("mod " + m.Folder, m.Name, under, new WithMenu(v, delegate
            {
                var l = new List<Entry>();
                Action edit = Tools.For(this, m);
                if (edit != null) l.Add(new Entry(T.Get("b.edit"), edit));
                if (m.Values.Count > 0) l.Add(new Entry(T.Get("tab.settings"), delegate { Values(m); }));
                if (i > 0) l.Add(new Entry(T.Get("m.up"), delegate { M.Move(m, -1); }));
                if (i < n - 1) l.Add(new Entry(T.Get("m.down"), delegate { M.Move(m, 1); }));
                if (Mods.CanShare(m)) l.Add(new Entry(T.Get("b.share"), delegate { M.Share(m); }));
                l.Add(new Entry(T.Get("b.folder"), delegate { A.OpenFolder(m.Dir); }));
                l.Add(new Entry(T.Get("b.remove"), delegate { Sure(m.Name, null, delegate { string why = M.Remove(m); if (why != null) A.Say(why); }); }));
                return l;
            }));
        }
        // An RPCS3 patch's own numbers.
        void Values(ModInfo m)
        {
            var p = new StackPanel();
            foreach (var x in m.Values)
            {
                ModValue v = x; Value c;
                if (v.Allowed.Count > 0)
                {
                    var names = new List<string>(); foreach (var a in v.Allowed) names.Add(a[0]);
                    var d = new Drop(names.ToArray(), v.Index(v.Value), v.Value); d.Changed += delegate (int k) { M.SetValue(m, v, v.Allowed[k][1]); }; c = d;
                }
                else { var f = new Field(v.Value, v.Name, 20); f.Done += delegate (string s) { if (v.Good(s)) M.SetValue(m, v, s.Trim()); else f.Box.Text = v.Value; }; c = new FieldValue(f, Ui.Col); }
                p.Children.Add(new Row(v.Name, null, c)); p.Children.Add(new Border { Height = 1, Background = Ui.Line });
            }
            p.Margin = new Thickness(12, 0, 12, 0);
            Shell.Sheet2(m.Name, new Scroll(p), 760, -520, null);
        }

        // -- what can be had --
        bool Fits(params string[] in1)
        {
            string all = BigList.Plain(string.Join(" ", in1));
            foreach (string w in BigList.Plain(looked).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries)) if (all.IndexOf(w, StringComparison.Ordinal) < 0) return false;
            return true;
        }
        Value Get(bool here, string id, string word, Action a)
        {
            if (here) return new Word(T.Get("m.here"));
            if (id != "" && M.Getting == id) return new Word(T.Get("st.install"));
            return new Buttons(new Btn(word, Look2.Plain, a));
        }
        void Browse()
        {
            string ver, game = M.GameModName(out ver); bool master = game == "GT5 Master Mod";
            if (Fits("GT5 Master Mod")) side.Add("get master", "GT5 Master Mod", M.MasterNewest, Get(master && !M.MasterIsNewer, "", T.Get(master ? "b.update" : "b.install"), M.GetMaster));
            if (Fits("GT5 Sound Mod", "Lunard")) side.Add("get sound", "GT5 Sound Mod", "Lunard", Get(M.Sounds == "on" || M.Sounds == "off", "", T.Get("b.website"), delegate { Hub.Open("https://www.gtplanet.net/forum/downloads/gran-turismo-5-sound-mod.7146/"); }));
            foreach (var x in M.Index)
            {
                var e = x; string name = Mods.Of(e, "name", 48), title = Mods.Of(e, "title", 80), by = Mods.Of(e, "author", 60), page = Mods.Of(e, "page", 300);
                if (!Fits(title, name, by, Mods.Of(e, "description", 300))) continue;
                bool newer; var h = M.Here(e, out newer);
                Value v = Get(h != null && !newer, name, T.Get(h != null ? "b.update" : "b.install"), delegate { M.Get(e); });
                if (Mods.Https(page)) v = new WithMenu(v, delegate { return new[] { new Entry(T.Get("b.website"), delegate { Hub.Open(page); }) }; });
                side.Add("get " + name, title != "" ? title : name, Under(Mods.Of(e, "version", 20), by), v);
            }
            bool head = false;
            foreach (var x in M.PatchList)
            {
                var r = x; string name = ModTools.Str(r, "name"), by = ModTools.Str(r, "author");
                if (!Fits(name, by, "RPCS3")) continue;
                if (!head) { side.Head("RPCS3"); head = true; }
                side.Add("patch " + name, name, by, Get(M.PatchHere(r), name, T.Get("b.install"), delegate { M.AddPatch(r); }));
            }
            if (M.Asking || M.PatchAsking) { var t = Ui.Label("...", 14, Ui.Dim); t.Margin = new Thickness(0, 18, 0, 0); side.List.Children.Add(t); }
        }

    }

    // A window that makes or changes something.
    class Tool { public string Id; public Action Open; }
    static class Tools
    {
        public static List<Tool> All(Page p)
        {
            var A = p.A; var l = new List<Tool>();
            Action<string, Action> add = delegate (string id, Action a) { l.Add(new Tool { Id = id, Open = a }); };
            add("cars", delegate { CarStats.Open(p.Shell); });
            add("engines", delegate { EngineSwaps.Open(p.Shell); });
            add("events", delegate { EventChanges.Open(p.Shell); });
            add("races", delegate { RaceMaker.Open(p.Shell); });
            add("shuffle", delegate { Shuffled(p); });
            add("seasonal", delegate { Seasonal.Open(p.Shell); });
            add("rivals", delegate { Rivals.Open(p.Shell); });
            add("onecar", delegate { OneCarRun.Open(p.Shell); });
            add("collections", delegate { Collections.Open(p.Shell); });
            add("traffic", delegate { Traffic.Open(p.Shell); });
            add("tracks", delegate { Tracks.Open(p.Shell); });
            if (A.Mods.Sounds == "on" || A.Mods.Sounds == "off") add("sounds", delegate { EngineSounds.Open(p.Shell); });
            add("hd", delegate { HdTextures.Open(p.Shell); });
            add("liveries", delegate { Liveries.Open(p.Shell); });
            add("pictures", delegate { OwnPictures.Open(p.Shell); });
            return l;
        }
        // The career's events in other places, from a number: the same number, the same career.
        public static void Shuffled(Page p)
        {
            var A = p.A; var s = p.Shell; Layer l = null; var d = new RowList(); var prizes = new OnOff(false, T.Get("on"), T.Get("off"));
            var seed = new Field(new Random(Environment.TickCount).Next(1, 99999).ToString(), "", 9);
            if (A.Look) seed.Box.Text = "48151";
            d.Add(T.Get("sh.seed"), null, new FieldValue(seed, Ui.Col)); d.Add(T.Get("sh.prizes"), null, prizes);
            var go = new Btn(T.Get("on.create"), Look2.Main, delegate
            {
                int n; if (!int.TryParse(seed.Box.Text.Trim(), System.Globalization.NumberStyles.None, System.Globalization.CultureInfo.InvariantCulture, out n)) { seed.Box.Focus(); seed.Box.SelectAll(); return; }
                var a = new List<string> { "shuffle", "--seed", n.ToString(System.Globalization.CultureInfo.InvariantCulture) }; if (prizes.S.Value) a.Add("--prize-cars");
                s.Close(l); A.Saves.Change("career_tool.py", a, delegate { A.Mods.Touch(); A.Say(T.Get("sh.done")); }, null);
            }) { HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 22, 10, 0) };
            var box = new StackPanel(); box.Children.Add(d); box.Children.Add(go);
            l = s.Sheet2(T.Get("mk.shuffle"), box, 620, -360, null);
        }
        // The window a mod of the port's own was made in.
        public static Action For(Page p, ModInfo m)
        {
            switch (m.Folder.ToLowerInvariant())
            {
                case "car-stats": return delegate { CarStats.Open(p.Shell); };
                case "engine-swap": return delegate { EngineSwaps.Open(p.Shell); };
                case "event-changes": return delegate { EventChanges.Open(p.Shell); };
            }
            if (m.Folder.StartsWith("race-", StringComparison.OrdinalIgnoreCase)) return delegate { if (!RaceMaker.Edit(p.Shell, m)) p.A.Say(T.Get("m.broken")); };
            return null;
        }
    }
}
