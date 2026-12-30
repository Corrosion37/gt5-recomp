// Every mod and extra as a card: a drawn picture (Art.cs), a name, one line, and its switch where one is enough. A press opens it: the picture
// large, its settings, and the button for its window. A new one is one entry in All, its two texts in TextsMods.cs and its picture.
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Gt5Launcher
{
    class ModCard
    {
        public string Id, Page;
        public string[] Keys = new string[0];        // its settings, by key or id: rows of the one settings list
        public string On;                            // what its switch writes into the first of them, where that isn't a plain on and off
        public string Folder;                        // the mod its window makes: with it there, the switch is the mod's
        public Action<Page> Open;                    // its window
        public string Word = "b.open";               // the word on the button that opens it
        public Func<Hub, bool> Has = delegate { return true; };
        public Func<Hub, string> Here;               // a word instead of the switch ("Installed"); null: nothing
        public string[] Facts = new string[0];       // what one must know first: a text's key, or "=F6"
        public string Name { get { return T.Get("g." + Id); } }
        public string Line { get { return T.Get("g." + Id + ".l"); } }
    }

    static class Gallery
    {
        public static readonly string[] Pages = { "career", "cars", "drive", "look", "online", "extra" };

        static readonly string[] Later = { "f.restart" };
        static ModCard Set(string id, string page, string on, params string[] keys) { return new ModCard { Id = id, Page = page, On = on, Keys = keys }; }
        static ModCard Win(string id, string page, Action<Page> open) { return new ModCard { Id = id, Page = page, Open = open }; }
        static ModCard Key(string id, string page, params string[] facts) { return new ModCard { Id = id, Page = page, Facts = facts }; }

        static readonly List<ModCard> list = new List<ModCard>
        {
            Win("races", "career", delegate (Page p) { RaceMaker.Open(p.Shell); }),
            Win("seasonal", "career", delegate (Page p) { Seasonal.Open(p.Shell); }),
            Win("rivals", "career", delegate (Page p) { Rivals.Open(p.Shell); }),
            Win("onecar", "career", delegate (Page p) { OneCarRun.Open(p.Shell); }),
            Win("collections", "career", delegate (Page p) { Collections.Open(p.Shell); }),
            Win("traffic", "career", delegate (Page p) { Traffic.Open(p.Shell); }),
            Set("hardmode", "career", null, "GT5_HARD_MODE"),
            Set("hardcore", "career", null, "GT5_HARDCORE"),
            new ModCard { Id = "events", Page = "career", Facts = Later, Folder = "event-changes", Open = delegate (Page p) { EventChanges.Open(p.Shell); } },
            new ModCard { Id = "shuffle", Page = "career", Folder = "shuffled-career", Open = delegate (Page p) { Tools.Shuffled(p); } },
            Win("newgame", "career", delegate (Page p) { ((PageSave)p.Shell.PageOf("save")).Plus(); }),
            Set("endurance", "career", null, "GT5_RACE_LAPS", "GT5_ENDURANCE", "PS3_RACE_CARS"),

            new ModCard { Id = "carstats", Page = "cars", Facts = Later, Folder = "car-stats", Open = delegate (Page p) { CarStats.Open(p.Shell); } },
            new ModCard { Id = "engines", Page = "cars", Facts = Later, Folder = "engine-swap", Open = delegate (Page p) { EngineSwaps.Open(p.Shell); } },
            Win("livery", "cars", delegate (Page p) { Liveries.Open(p.Shell); }),
            new ModCard { Id = "sounds", Page = "cars", Has = delegate (Hub A) { return A.Mods.Sounds == "on" || A.Mods.Sounds == "off"; }, Open = delegate (Page p) { EngineSounds.Open(p.Shell); } },
            new ModCard { Id = "psp", Page = "cars", Keys = new[] { "GT5_PSP_CARS" }, Open = delegate (Page p) { PspCars.Open(p.Shell); } },
            Set("cockpits", "cars", null, "GT5_STD_COCKPIT"),
            Set("headlights", "cars", null, "PS3_HEADLIGHTS", "PS3_HEADLIGHT_POWER"),
            Set("grip", "cars", null, "grip"),

            Set("radar", "drive", "1", "GT5_HUD_RADAR", "GT5_HUD_RADAR_POS", "GT5_HUD_RADAR_SIZE", "GT5_HUD_RADAR_RANGE", "GT5_HUD_RADAR_KEEP"),
            Set("spotter", "drive", "voice", "GT5_SPOTTER", "GT5_SPOTTER_VOLUME"),
            Set("engineer", "drive", null, "GT5_ENGINEER", "GT5_SPOTTER_VOLUME"),
            new ModCard { Id = "ghostrace", Page = "drive", Keys = new[] { "GT5_GHOST_RACE" }, Open = delegate (Page p) { GhostRace.Open(p.Shell); } },
            Win("laps", "drive", delegate (Page p) { LapCompare.Open(p.Shell); }),
            Set("meters", "drive", null, "GT5_HUD_METER", "GT5_HUD_INPUTS", "GT5_HUD_DELTA", "GT5_HUD_SECTORS", "GT5_HUD_FUEL", "GT5_HUD_OVERTAKE", "GT5_HUD_NAMES"),
            Set("drift", "drive", null, "GT5_HUD_DRIFT"),
            Set("weather", "drive", null, "GT5_RAIN"),
            Set("bumps", "drive", null, "GT5_BUMPS"),
            Key("autopilot", "drive", "=F1"),
            Set("headtrack", "drive", "1", "PS3_HEADTRACK"),
            Set("telemetry", "drive", null, "GT5_TELEMETRY"),

            Win("hd", "look", delegate (Page p) { HdTextures.Open(p.Shell); }),
            Win("pictures", "look", delegate (Page p) { OwnPictures.Open(p.Shell); }),
            Set("glass", "look", null, "GT5_FINE_GLASS"),
            Set("dirt", "look", null, "GT5_CAR_DIRT", "GT5_DIRT_LIMIT", "GT5_CAR_MARKS"),
            Set("menus", "look", "night", "GT5_MENU_STYLE"),
            Set("colours", "look", null, "GT5_LOOK", "GT5_LOOK_BRIGHT", "GT5_LOOK_CONTRAST", "GT5_LOOK_COLOUR", "GT5_LOOK_WARM", "GT5_LOOK_SHARPEN"),
            Key("freecam", "look", "=F6"),
            Key("photo", "look", "=F6", "=F1"),
            Key("hudedit", "look", "=F1"),
            Set("music", "look", null, "GT5_MUSIC", "GT5_MUSIC_SHUFFLE", "GT5_MUSIC_NONSTOP", "GT5_SONG_CARD"),

            Win("parties", "online", delegate (Page p) { Online(p, "parties"); }),
            Win("lan", "online", delegate (Page p) { Online(p, "lan"); }),
            new ModCard { Id = "playercard", Page = "online", Keys = new[] { "GT5_ROOM_CARD" }, Open = delegate (Page p) { PlayerCard.Open(p.Shell); } },
            new ModCard { Id = "partygames", Page = "online", Keys = new[] { "GT5_PARTY" }, Word = "g.parties", Open = delegate (Page p) { Online(p, "parties"); } },
            Set("split", "online", "4", "GT5_SPLIT_BOTS"),
            Win("pinkslip", "online", delegate (Page p) { Online(p, "parties"); }),
            Win("ghosts", "online", delegate (Page p) { SaveEdit.Open(p.Shell, "ghosts"); }),

            new ModCard { Id = "master", Page = "extra", Word = "b.install", Facts = new[] { "f.build" }, Here = delegate (Hub A) { return !Master(A) ? null : T.Get(A.Mods.MasterIsNewer ? "b.update" : "m.here"); },
                          Open = delegate (Page p) { if (!Master(p.A) || p.A.Mods.MasterIsNewer) p.A.Mods.GetMaster(); } },
            Win("sync", "extra", delegate (Page p) { SaveSync.Open(p.Shell); }),
            Win("phone", "extra", delegate (Page p) { PhoneDash.Open(p.Shell); }),
            Win("steam", "extra", delegate (Page p) { SteamAdd.Open(p.Shell); }),
            Win("tracks", "extra", delegate (Page p) { Tracks.Open(p.Shell); }),
            Set("highlights", "extra", null, "GT5_HIGHLIGHTS"),
            Win("vertical", "extra", delegate (Page p) { VerticalVideo.Open(p.Shell); }),
            Win("careercard", "extra", delegate (Page p) { CareerCard.Open(p.Shell); }),
            Set("chat", "extra", null, "GT5_CHAT", "GT5_CHAT_CHANNEL"),
            Key("video", "extra", "=F9"),
        };
        static bool Master(Hub A) { string v; return A.Mods.GameModName(out v) == "GT5 Master Mod"; }
        static void Online(Page p, string part) { p.Shell.CloseAll(); p.Shell.Go("online"); ((PageOnline)p.Shell.PageOf("online")).Open(part); }

        // The cards of one page ("all": of each), that fit the words looked for.
        public static List<ModCard> Of(Hub A, string page, string looked)
        {
            var l = new List<ModCard>(); string[] w = BigList.Plain(looked).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            foreach (var c in list)
            {
                if ((page != "all" && w.Length == 0 && c.Page != page) || !c.Has(A)) continue;
                string all = BigList.Plain(c.Name + " " + c.Line + " " + T.English("g." + c.Id) + " " + T.English("g." + c.Id + ".l")); bool ok = true;
                foreach (string s in w) if (all.IndexOf(s, StringComparison.Ordinal) < 0) ok = false;
                if (ok) l.Add(c);
            }
            return l;
        }

        // -- its switch --
        public static SetRow Row(string key) { foreach (var r in SettingsTable.Rows) if (r.Key == key || r.Id == key) return r; return null; }
        static ModInfo Made(Hub A, ModCard c) { return c.Folder == null ? null : A.Mods.List().Find(delegate (ModInfo m) { return m.Folder.Equals(c.Folder, StringComparison.OrdinalIgnoreCase); }); }
        // null: it has none.
        public static bool? IsOn(Hub A, ModCard c)
        {
            var m = Made(A, c); if (m != null) return A.Mods.NeedsBuild(m) ? (bool?)null : A.Mods.IsOn(m);
            var r = c.Keys.Length == 0 ? null : Row(c.Keys[0]); if (r == null) return null;
            if (r.Kind == "bool") return A.Rows.IsOn(r);
            if (c.On == null) return null;
            string v = A.S.Get(r.Key).Trim(); return v != "" && v != "0" && !v.Equals("off", StringComparison.OrdinalIgnoreCase);
        }
        public static void Turn(Hub A, ModCard c, bool on)
        {
            var m = Made(A, c); if (m != null) { A.Mods.Set(m, on); return; }
            var r = Row(c.Keys[0]); A.Rows.Turn(r, on, c.On);
        }

        // -- opened --
        public static void Show(Page p, ModCard c, Action closed)
        {
            var s = p.Shell; var A = p.A; Layer l = null;
            var pic = new Border { Width = 352, Height = 198, CornerRadius = new CornerRadius(8), Background = Art.Brush(c.Id, 352, s), HorizontalAlignment = HorizontalAlignment.Left };
            var line = Ui.Label(c.Line, 16.5, Ui.Text); line.TextWrapping = TextWrapping.Wrap; line.TextTrimming = TextTrimming.None; line.VerticalAlignment = VerticalAlignment.Top; line.LineHeight = 24;
            var facts = new WrapPanel { Margin = new Thickness(0, 16, 0, 0) };
            foreach (string f in c.Facts) if (f[0] != '=') facts.Children.Add(new Border { Height = 28, CornerRadius = new CornerRadius(6), Background = Ui.Card, Padding = new Thickness(11, 0, 11, 1), Margin = new Thickness(0, 0, 8, 8), Child = Ui.Label(T.Get(f), 13, Ui.Text) });
            var words = new StackPanel(); words.Children.Add(line);
            for (int i = 1; T.Has("g." + c.Id + "." + i); i++)
            {
                string text = T.Get("g." + c.Id + "." + i); bool point = text.StartsWith("- ");
                var step = Ui.Label(point ? text.Substring(2) : text, 14, Ui.Dim); step.TextWrapping = TextWrapping.Wrap; step.TextTrimming = TextTrimming.None;
                var d = new DockPanel { Margin = new Thickness(0, i == 1 ? 14 : 8, 0, 0) };
                var n = Ui.Bold(i.ToString(), 12, Ui.Text); n.HorizontalAlignment = HorizontalAlignment.Center;
                d.Children.Add(point ? new Border { Width = 6, Height = 6, CornerRadius = new CornerRadius(3), Background = Ui.Knob, Margin = new Thickness(8, 8, 18, 0), VerticalAlignment = VerticalAlignment.Top }
                                     : new Border { Width = 22, Height = 22, CornerRadius = new CornerRadius(11), Background = Ui.Off, Child = n, Margin = new Thickness(0, 0, 10, 0), VerticalAlignment = VerticalAlignment.Top });
                d.Children.Add(step); words.Children.Add(d);
            } if (facts.Children.Count > 0) words.Children.Add(facts);
            var right = new Grid { Margin = new Thickness(376, 2, 12, 0) }; right.Children.Add(words);
            string here = c.Here == null ? null : c.Here(A);
            if (c.Open != null && here != T.Get("m.here"))
                right.Children.Add(new Btn(here ?? T.Get(c.Word), Look2.Main, delegate { s.Close(l); c.Open(p); }) { HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Bottom, MinWidth = 132, Height = 40 });
            else if (here != null) { var t = Ui.Label(here, 14.5, Ui.Dim); t.VerticalAlignment = VerticalAlignment.Bottom; right.Children.Add(t); }
            var top = new Grid { Margin = new Thickness(0, 0, 0, 14) }; top.Children.Add(pic); top.Children.Add(right);

            var rows = new RowList(); Action fill = null; string sign = null;
            fill = delegate
            {
                var show = new List<SetRow>(); string now = "";
                foreach (string k in c.Keys) { var r = Row(k); if (r != null && A.Rows.There(r.When)) { show.Add(r); now += r.Id + " "; } }
                if (now == sign) return;                                       // the same rows as before: they show their values themselves
                sign = now; var was = s.Current as Row; string at = was == null ? null : was.Id;
                rows.Children.Clear();
                foreach (var x in show)
                {
                    var r = x; Row row = null; Value v = A.Rows.Make(r, delegate { row.Changed = A.Rows.Changed(r); A.Later(fill); });
                    row = rows.Add(T.Of(r.Name), null, v); row.Id = r.Id; row.Changed = A.Rows.Changed(r); row.Undo = delegate { A.Rows.Undo(r); sign = null; fill(); };
                    if (r.Id == at) { s.Settle(); s.Put(row, s.ByKeys); }
                }
            };
            fill();
            var box = new StackPanel(); box.Children.Add(top); box.Children.Add(rows);
            l = s.Sheet2(c.Name, new Scroll(box), 836, -620, closed);
        }
    }

    // One card. Ok or a press opens it; the switch works by itself.
    class CardBox : Stop
    {
        public const double Wide = 260, High = 146.25;
        public readonly ModCard C;
        readonly Page page;
        readonly Border pic, edge;
        readonly ContentControl end = new ContentControl { Focusable = false, VerticalAlignment = VerticalAlignment.Center };
        public CardBox(Page p, ModCard c, Action opened)
        {
            C = c; page = p; Say = c.Name; Cursor = Cursors.Hand; CornerRadius = new CornerRadius(9); Width = Wide + 3; Margin = new Thickness(0, 0, 0, 14); HorizontalAlignment = HorizontalAlignment.Left;
            pic = new Border { Height = High, CornerRadius = new CornerRadius(7.5, 7.5, 0, 0), Background = Ui.Hot };
            var name = Ui.Bold(c.Name, 14.5, Ui.Text);
            var line = Ui.Label(c.Line, 12.5, Ui.Dim); line.TextWrapping = TextWrapping.Wrap; line.MaxHeight = 35; line.VerticalAlignment = VerticalAlignment.Top;
            var head = new DockPanel { Height = 26, Margin = new Thickness(0, 9, 0, 3) }; DockPanel.SetDock(end, Dock.Right); head.Children.Add(end); head.Children.Add(name);
            var text = new StackPanel { Margin = new Thickness(13, 0, 11, 13) }; text.Children.Add(head); text.Children.Add(line);
            var all = new StackPanel(); all.Children.Add(pic); all.Children.Add(text);
            edge = new Border { CornerRadius = new CornerRadius(7.5), Child = all }; Child = edge;
            Click += delegate { Gallery.Show(page, C, opened); };
            Fresh(); Look();
            // The pictures come one after the other, so the page is there at once.
            if (Ui.Still) Draw(); else Dispatcher.BeginInvoke(DispatcherPriority.Background, new Action(Draw));
        }
        void Draw() { pic.Background = Art.Brush(C.Id, Wide, page.Shell); }
        // As things are now.
        public void Fresh()
        {
            string here = C.Here == null ? null : C.Here(page.A); bool? on = Gallery.IsOn(page.A, C);
            if (here != null) { end.Content = Ui.Label(here, 12.5, Ui.Dim); return; }
            if (on == null) { string key = Array.Find(C.Facts, delegate (string f) { return f[0] == '='; }); end.Content = key == null ? null : Cap(key.Substring(1)); return; }
            var s = end.Content as Switch; if (s != null) { s.Value = on.Value; return; }
            s = new Switch(on.Value) { Margin = new Thickness(10, 0, 0, 0) }; s.Changed += delegate (bool now) { Gallery.Turn(page.A, C, now); }; end.Content = s;
        }
        // The key that does it in the game.
        static Border Cap(string key) { return new Border { Height = 22, MinWidth = 30, CornerRadius = new CornerRadius(5), Background = Ui.Off, Padding = new Thickness(7, 0, 7, 1), Margin = new Thickness(10, 0, 0, 0), Child = Ui.Label(key, 12, Ui.Text) }; }
        public Switch Switch { get { return end.Content as Switch; } }
        protected override void Look() { base.Look(); if (edge != null) edge.Background = over || mark ? Ui.Hot : Ui.Card; }
    }
}
