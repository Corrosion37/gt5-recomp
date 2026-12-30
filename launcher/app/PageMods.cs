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
        Side side; string looked = ""; Field find; Hero hero; readonly Dictionary<string, Band> bands = new Dictionary<string, Band>();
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
            side = Side.OfPage("mods", T.Get("tab.mods")); Children.Add(side);
            side.Part("all", T.Get("g.all")); foreach (string p in Gallery.Pages) side.Part(p, T.Get("g.p." + p));
            side.AtLeft(new Border { Width = 1, Height = 20, Background = Ui.Off, Margin = new Thickness(6, 0, 14, 0) });
            foreach (string p in new[] { "browse", "installed" }) side.Part(p, T.Get("m." + p));
            side.Slides();
            find = new Field(looked, T.Get("search"), 60); find.Typed += delegate (string s) { looked = s; if (side.At == "installed") side.Open("all"); else { Head(side.At); side.Again(); } }; side.Find.Child = find;
            side.Fill = delegate (string id) { if (id == "installed") Installed(); else if (id == "browse") Browse(); else Cards(id); };
            side.Top = Top;
            M.Changed += delegate { if (Shell != null && Shell.PageOf("mods") == this && side.At != "") Fresh(); };
        }
        // What is printed above the parts: a poster of the liked ones, or the part's own paper.
        void Head(string id)
        {
            if (id == "all" && looked.Trim() == "") { if (hero == null) hero = new Hero(this, Gallery.Liked(A), Fresh); side.Paper1 = hero; return; }
            Band b; if (!bands.TryGetValue(id, out b))
            {
                var ids = new List<string>(id == "browse" ? new[] { "livery", "sounds", "hd", "tracks" } : new string[0]);
                if (id == "installed") { foreach (var c in Gallery.Of(A, "all", "")) if (Gallery.IsOn(A, c) == true) ids.Add(c.Id); } else if (id != "browse") foreach (var c in Gallery.Of(A, id, "")) ids.Add(c.Id);
                bands[id] = b = new Band(id == "all" ? "mods" : id, id == "browse" || id == "installed" ? T.Get("m." + id) : id == "all" ? T.Get("tab.mods") : T.Get("g.p." + id), ids, Shell);
            }
            side.Paper1 = b;
        }
        FrameworkElement Top(string id)
        {
            Head(id); if (id == "browse") { M.AskIndex(); M.AskPatches(); } return null;
        }
        public static string Under(params string[] parts) { var l = new List<string>(); foreach (string p in parts) if (!string.IsNullOrEmpty(p)) l.Add(p); return string.Join("  ·  ", l.ToArray()); }

        // -- the cards --
        UniformGrid Row4() { var g = new UniformGrid { Columns = 4, Margin = new Thickness(-7, 4, -7, 0) }; side.List.Children.Add(g); return g; }
        List<CardBox> boxes = new List<CardBox>();
        void Cards(string id)
        {
            var was = Shell == null ? null : Shell.Current as CardBox; boxes = new List<CardBox>();
            var l = Gallery.Of(A, id, looked); bool heads = id == "all" && looked.Trim() == "";
            if (heads) { side.Head(T.Get("g.liked")); var top = Row4(); foreach (var c in Gallery.Liked(A)) { if (top.Children.Count == 8) break; var b = new CardBox(this, c, Fresh); top.Children.Add(b); boxes.Add(b); } }
            if (l.Count == 0) { var t = Ui.Label(T.Get("search.none"), 15, Ui.Dim); t.Margin = new Thickness(0, 24, 0, 0); side.List.Children.Add(t); return; }
            string page = null; UniformGrid g = null;
            foreach (var c in l)
            {
                if (g == null || (heads && c.Page != page)) { if (heads) side.Head(T.Get("g.p." + c.Page)); page = c.Page; g = Row4(); }
                var b = new CardBox(this, c, Fresh); g.Children.Add(b); boxes.Add(b);
            }
            if (was != null) { var back = boxes.Find(delegate (CardBox b) { return b.C == was.C; }); if (back != null) { Shell.Settle(); Shell.Put(back, Shell.ByKeys); } }
        }
        // Everything as it is now. Cards stay where they are unless another one has come.
        void Fresh()
        {
            if (side.At == "browse" || side.At == "installed") { side.Again(); return; }
            var l = Gallery.Of(A, side.At, looked);
            int seen = new HashSet<ModCard>(boxes.ConvertAll(delegate (CardBox b) { return b.C; })).Count;
            if (l.Count == seen && boxes.TrueForAll(delegate (CardBox b) { return l.Contains(b.C); })) foreach (var b in boxes) b.Fresh(); else side.Again();
        }

        // -- installed --
        void Installed()
        {
            var tools = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 2, 10, 10) };
            tools.Children.Add(new Btn(T.Get("mk.sets"), Look2.Plain, delegate { ModSets.Open(Shell); }) { Margin = new Thickness(0, 0, 10, 0) }); tools.Children.Add(new Btn(T.Get("m.add"), Look2.Plain, M.Add));
            IconBtn dots = null; dots = new IconBtn(Ui.Dots, T.Get("more"), 38, delegate { Rect r = Ui.Where(dots, Shell); Shell.OpenMenu(new Rect(r.Right - 260, r.Top, 260, r.Height), 260, new[] { new Entry(T.Get("mk.again"), M.Build) }); }) { Margin = new Thickness(6, 0, -6, 0) };
            tools.Children.Add(dots); side.List.Children.Add(tools);
            string ver, game = M.GameModName(out ver); var l = M.List(); var packs = M.Packs(); var themes = M.Themes();
            var ons = Gallery.Of(A, "all", "").FindAll(delegate (ModCard c) { return c.Folder == null && Gallery.IsOn(A, c) == true; });
            if (game == "" && l.Count == 0 && packs.Count == 0 && themes.Count == 0 && ons.Count == 0)
            {
                side.List.Children.Add(new Nothing(T.Get("ml.none"), new Btn(T.Get("m.browse"), Look2.Main, delegate { side.Open("browse"); }), "empty") { Margin = new Thickness(0, 6, 0, 0) }); return;
            }
            if (game != "")
            {
                bool master = game == "GT5 Master Mod";
                Value v = master && M.MasterIsNewer ? new Buttons(new Btn(T.Get("b.update"), Look2.Plain, M.GetMaster)) : null;
                side.Add(new ArtRow(game, Under(master && M.MasterHere != "" ? M.MasterHere : ver, master ? T.Get("g.master.l") : ""), new WithMenu(v, delegate { return new[] { new Entry(T.Get("b.remove"), delegate { Sure(game, T.Get("mod.ask.remove.text"), delegate { M.GameMod(null, null); }); }) }; }), master ? "master" : null, null, Shell) { Id = "game" });
                if (master)
                {
                    string cam = M.DebugCamera, snd = M.Sounds;
                    if (cam != "") { var s = new Switch(cam == "on"); s.Changed += M.SetDebugCamera; side.Add(new ArtRow(T.Get("m.debugcam"), T.Get("ml.cam"), s, "freecam", null, Shell) { Id = "cam" }); }
                    if (snd == "on" || snd == "off") { var s = new Switch(snd == "on"); s.Changed += M.SetSounds; side.Add(new ArtRow("GT5 Sound Mod", T.Get("ml.sound"), s, "sounds", null, Shell) { Id = "sound" }); }
                }
            }
            for (int i = 0; i < l.Count; i++) One(l[i], i, l.Count);
            if (packs.Count > 0) side.Head(T.Get("m.textures"));
            foreach (var p in packs)
            {
                string name = p.Key; bool on = p.Value; var s = new Switch(on);
                s.Changed += delegate (bool now) { on = now; M.SetPack(name, now); };
                side.Add(new ArtRow(name, null, new WithMenu(s, delegate { return new[] { new Entry(T.Get("b.folder"), delegate { A.OpenFolder(System.IO.Path.Combine(M.Textures(on ? "replace" : "off"), name)); }), new Entry(T.Get("b.remove"), delegate { Sure(name, null, delegate { M.RemovePack(name, on); }); }) }; }), "hd", null, Shell) { Id = "tex " + name });
            }
            if (themes.Count > 0) side.Head(T.Get("m.themes"));
            foreach (string t in themes) { string name = t; side.Add(new ArtRow(name, null, new WithMenu(null, delegate { return new[] { new Entry(T.Get("b.remove"), delegate { Sure(name, null, delegate { M.RemoveTheme(name); }); }) }; }), "menus", null, Shell) { Id = "theme " + name }); }
            // What is on of the cards.
            if (ons.Count > 0) side.Head(T.Get("ml.on"));
            foreach (var x in ons)
            {
                var c = x; var s = new Switch(true); s.Changed += delegate (bool now) { Gallery.Turn(A, c, now); };
                side.Add(new ArtRow(c.Name, c.Line, new WithBtn(s, new Btn(T.Get("b.open"), Look2.Plain, delegate { Gallery.Show(this, c, Fresh); })), c.Id, null, Shell) { Id = "on " + c.Id });
            }
        }
        void Sure(string what, string text, Action yes) { Shell.Ask(string.Format(T.Get("sure.remove"), what), text, T.Get("b.remove"), T.Get("b.cancel"), yes, null); }

        void One(ModInfo m, int i, int n)
        {
            string under = Under(M.Broken(m) ? T.Get("m.broken") : !M.Fits(m) ? T.Get("m.other") : "", m.Version, m.Source == "rpcs3" ? "RPCS3" : "", m.Author, m.Cars ? T.Get("ml.cars") : "", m.Events ? T.Get("ml.events") : "", m.Files ? T.Get("ml.files") : "", m.Code ? T.Get("ml.code") : "");
            Value v;
            if (M.NeedsBuild(m)) v = new Buttons(new Btn(T.Get("b.build"), Look2.Plain, M.Build));
            else { var s = new Switch(M.IsOn(m)); s.Changed += delegate (bool on) { M.Set(m, on); }; v = s; }
            side.Add(new ArtRow(m.Name, under, new WithMenu(v, delegate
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
            }), ArtRow.ArtOf(m), ArtRow.Preview(m.Dir), Shell) { Id = "mod " + m.Folder });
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
        // What stands at the end of a wide card.
        static FrameworkElement End(bool here, string word, bool main, Action a)
        {
            if (here) return Ui.Label(T.Get("m.here"), 14, Ui.Dim);
            return main ? new Btn(word, Look2.Main, a) { MinWidth = 112 } : new CardBtn(word, a) { MinWidth = 112 };
        }
        // The Sound Mod's zip can't be fetched from here: its page, then the file.
        public void Sound()
        {
            string ver; Layer l = null; bool master = M.GameModName(out ver) == "GT5 Master Mod"; var p = new RowList();
            if (!master) p.Add("1.  " + T.Get("ml.s.master"), null, new Buttons(new Btn(T.Get("b.install"), Look2.Plain, delegate { Shell.Close(l); M.GetMaster(); })));
            p.Add((master ? "1.  " : "2.  ") + T.Get("ml.s.page"), "GTPlanet  ·  3.1 " + T.Get("unit.gb"), new Buttons(new Btn(T.Get("b.website"), Look2.Plain, delegate { Hub.Open("https://www.gtplanet.net/forum/downloads/gran-turismo-5-sound-mod.7146/"); })));
            p.Add((master ? "2.  " : "3.  ") + T.Get("ml.s.file"), null, new Buttons(new Btn(T.Get("slip.choose"), Look2.Plain, delegate { Shell.Close(l); M.Add(); }) { Active = master }));
            l = Shell.Sheet2("GT5 Sound Mod", p, 640, -420, null);
        }
        void Browse()
        {
            string ver, game = M.GameModName(out ver); bool master = game == "GT5 Master Mod";
            if (Fits("GT5 Master Mod", "Nenkai ddm"))
                side.List.Children.Add(new BigCard("master", "GT5 Master Mod", T.Get("g.master.l"), Under("Nenkai, ddm", M.MasterNewest), new[] { T.Get("g.parties"), T.Get("g.lan"), "My Game", T.Get("m.debugcam") }, End(master && !M.MasterIsNewer, T.Get(master ? "b.update" : "b.install"), !master || M.MasterIsNewer, M.GetMaster), Shell));
            if (Fits("GT5 Sound Mod", "Lunard"))
                side.List.Children.Add(new BigCard("sounds", "GT5 Sound Mod", T.Get("ml.sound"), "Lunard", new string[0], End(M.Sounds == "on" || M.Sounds == "off", T.Get("ml.get"), false, Sound), Shell));
            foreach (var x in M.Index)
            {
                var e = x; string name = Mods.Of(e, "name", 48), title = Mods.Of(e, "title", 80), by = Mods.Of(e, "author", 60), page = Mods.Of(e, "page", 300);
                if (!Fits(title, name, by, Mods.Of(e, "description", 300))) continue;
                bool newer; var h = M.Here(e, out newer);
                Value v = Get(h != null && !newer, name, T.Get(h != null ? "b.update" : "b.install"), delegate { M.Get(e); });
                if (Mods.Https(page)) v = new WithMenu(v, delegate { return new[] { new Entry(T.Get("b.website"), delegate { Hub.Open(page); }) }; });
                side.Add(new ArtRow(title != "" ? title : name, Under(Mods.Of(e, "description", 300), by, Mods.Of(e, "version", 20)), v, null, null, Shell) { Id = "get " + name });
            }
            bool head = false;
            foreach (var x in M.PatchList)
            {
                var r = x; string name = ModTools.Str(r, "name"), by = ModTools.Str(r, "author");
                if (!Fits(name, by, "RPCS3")) continue;
                if (!head) { side.Head("RPCS3"); head = true; }
                side.Add(new ArtRow(name, Under(by, ModTools.Str(r, "notes").Replace("\n", " ").Trim()), Get(M.PatchHere(r), name, T.Get("b.install"), delegate { M.AddPatch(r); }), null, null, Shell) { Id = "patch " + name });
            }
            if (side.List.Children.Count == 0) { var t = Ui.Label(T.Get("search.none"), 15, Ui.Dim); t.Margin = new Thickness(0, 24, 0, 0); side.List.Children.Add(t); }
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
        // The career's events in other places (CareerHome.cs).
        public static void Shuffled(Page p) { ShuffledCareer.Open(p.Shell); }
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
