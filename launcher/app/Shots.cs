// --screenshot <folder>: every page and state as a picture, without a window: the same Shell, laid out and drawn in memory.
//   more words: "online" asks GitHub first (an update shows as it would), "all" draws every language, "check" looks each picture over for
//   text that is cut off or lies on other text and writes what it finds to check.txt, "only=mods_,card_" just those whose names begin so, "150" / "200" draw at that Windows scale, "click"
//   uses everything once instead (Clicks.cs).
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Gt5Launcher
{
    static class Shots
    {
        static string dir, lang;
        static double scale = 1;
        static bool check;
        static string[] only = new string[0];    // "only=mods_,card_": just the pictures whose names begin so
        static readonly StringBuilder found = new StringBuilder();
        public static int Count, Bad;

        public static int Run(string[] args)
        {
            var words = new List<string>(args); words.RemoveAt(0);
            dir = words.Count > 0 ? words[0] : "."; if (words.Count > 0) words.RemoveAt(0);
            Directory.CreateDirectory(dir);
            check = words.Contains("check");
            foreach (string w in words) if (w.StartsWith("only=")) only = w.Substring(5).Split(',');
            foreach (string w in words) { int p; if (int.TryParse(w, out p) && p >= 100 && p <= 400) scale = p / 100.0; }
            Ui.Still = true;
            if (words.Contains("click")) return Clicks.Run(dir);
            var langs = words.FindAll(delegate (string w) { return Array.IndexOf(T.Codes, w) >= 0; });       // one by its code, or all
            if (words.Contains("all")) langs = new List<string>(T.Codes); else if (langs.Count == 0) langs.Add("");
            foreach (string l in langs)
            {
                lang = l;
                var hub = new Hub(new Paths(), true);
                if (l != "") T.Use(l);
                if (words.Contains("online")) { hub.Up.Check(); Wait(8000, delegate { return hub.Up.Latest != "" || hub.Up.Error != ""; }); }
                if (words.Contains("share")) { Share(New(hub)); continue; }
                if (words.Contains("cars")) { CarWindows(New(hub)); continue; }
                if (words.Contains("pc")) Pc(New(hub)); else Pages(hub);
            }
            if (check) foreach (string k in T.Missing) { Bad++; found.Append("no text: " + k + "\r\n"); }
            if (check) File.WriteAllText(Path.Combine(dir, "check.txt"), Count + " pictures, " + Bad + " findings\r\n" + found, new UTF8Encoding(false));
            return Bad == 0 ? 0 : 4;
        }
        public static void Wait(int ms, Func<bool> done)
        {
            var until = DateTime.Now.AddMilliseconds(ms);
            while (DateTime.Now < until && !done()) { Pump(); Thread.Sleep(15); }
            Pump();
        }
        public static void Pump() { Dispatcher.CurrentDispatcher.Invoke(DispatcherPriority.ApplicationIdle, new Action(delegate { })); }

        public static Shell New(Hub hub) { return New(hub, MainWindow.W, MainWindow.H); }
        public static Shell New(Hub hub, double w, double h)
        {
            var s = new Shell(hub); hub.Shell = s;
            s.Width = w; s.Height = h;
            s.Build();
            Lay(s);
            return s;
        }
        public static void Lay(Shell s) { var z = new Size(s.Width, s.Height); s.Measure(z); s.Arrange(new Rect(z)); s.UpdateLayout(); Pump(); s.UpdateLayout(); }

        static void Pages(Hub hub)
        {
            var s = New(hub);
            s.Go("settings"); s.Go("play"); Shot(s, "play_here");                    // as this install would show it now
            PagePlay.Clock = 7; PagePlay.Started = false; s.Go("settings"); s.Go("play"); Shot(s, "play_first"); s.Do(NavKey.Up); s.Do(NavKey.Up); Shot(s, "play_first_keys"); s.MouseTakesOver();
            PagePlay.Clock = 12; PagePlay.Started = true; s.Go("settings"); s.Go("play"); Shot(s, "play");
            foreach (int h in new[] { 7, 19, 23 }) { PagePlay.Clock = h; s.Go("settings"); s.Go("play"); Shot(s, "play_" + h); } PagePlay.Clock = 19;
            hub.Game.ShowTest(RunEnd.Crash); Shot(s, "play_crash"); hub.Game.Forget();
            hub.Game.ShowStaysTest(); Shot(s, "play_stays"); hub.Game.Forget();
            hub.Up.ShowAside(null, ""); Shot(s, "play_aside"); hub.Up.Aside = null; s.RefreshAll();
            PagePlay.Updates = 0.43; s.RefreshAll(); Shot(s, "play_update"); PagePlay.Updates = -1;
            var net = new UpdateSteps(DateTime.Now); net.Line("fatal: unable to access: Failed to connect to github.com port 443", DateTime.Now); net.Line("update: couldn't reach GitHub", DateTime.Now);
            hub.Up.Line = hub.Up.Stopped(hub.P, net); s.RefreshAll(); Shot(s, "play_stopped"); hub.Up.Line = null; s.RefreshAll();
            Work(s);
            HelpMenu.Open(s); Shot(s, "help"); s.CloseAll();
            VersionPart.Open(hub); Shot(s, "version"); Find<Segments>(s.Over, 0).On(NavKey.Right); Shot(s, "version_ask"); s.CloseAll();
            s.Ask(string.Format(T.Get("move.to"), "F:\\Games\\GT5-PC"), string.Format(T.Get("move.gb"), 41), T.Get("b.move"), T.Get("b.cancel"), null, null); Shot(s, "move"); s.CloseAll();
            Sizes(hub);
            hub.Shell = s;
            var set = (PageSettings)s.PageOf("settings");
            s.Go("settings");
            foreach (string p in new[] { "graphics", "controls", "game", "all" }) { set.Open(p); Shot(s, "settings_" + p); }
            string mus = s.A.S.Get("GT5_MUSIC"); s.A.S.Set("GT5_MUSIC", "1"); set.Open("game"); s.MouseTakesOver(); for (int i = 0; i < 3; i++) s.Do(NavKey.Down); s.Do(NavKey.Left); Shot(s, "settings_music"); s.A.S.Set("GT5_MUSIC", mus); s.MouseTakesOver();
            set.Open("graphics");
            var d = Find<Drop>(set, 0); if (d != null) { d.Open(); Shot(s, "settings_list"); s.CloseAll(); }
            set.Open("graphics"); s.Do(NavKey.Down); s.Do(NavKey.Down); s.Do(NavKey.Down); s.Do(NavKey.Right); Shot(s, "settings_keys"); s.Do(NavKey.Undo); s.MouseTakesOver();
            Controls(s);
            s.Go("mods");
            var mods = (PageMods)s.PageOf("mods");
            foreach (string p in mods.Side.Tabs.ConvertAll(delegate (Tab t) { return t.Id; })) { mods.Side.Open(p); Shot(s, "mods_" + p); }
            mods.Side.Open("all"); foreach (var c in Gallery.Of(s.A, "all", "")) { Gallery.Show(mods, c, null); Shot(s, "card_" + c.Id); s.CloseAll(); }
            Live.Show(s, mods, delegate (string n) { Shot(s, n); });
            mods.Side.Open("installed");
            foreach (var t in Tools.All(mods)) { t.Open(); Inside(s, "tool_" + t.Id); s.CloseAll(); }
            ModSets.Open(s); Shot(s, "mods_sets"); s.CloseAll();
            mods.Sound(); Shot(s, "mods_sound"); s.CloseAll();
            PspCars.Open(s); Inside(s, "mods_psp_cars"); s.CloseAll();
            CarWindows(s);
            GhostRace.Open(s); Inside(s, "mods_ghost_race"); s.CloseAll();
            PlayerCard.Open(s); Shot(s, "mods_playercard"); s.CloseAll();
            Livery(s);
            Share(s);
            s.Go("save");
            var save = (PageSave)s.PageOf("save");
            foreach (string p in new[] { "profiles", "backups", "import" }) { save.Open(p); Shot(s, "save_" + p); }
            save.Open("backups"); Find<Btn>(save, 0).Press(); Shot(s, "save_backup"); s.CloseAll();
            save.Open("profiles");
            Edit(s);
            s.Go("online"); Online(s);
            Pc(s);
        }
        // The pages in the smallest window, on a large screen, and the Mods page gone down.
        static void Sizes(Hub hub)
        {
            foreach (var z in new[] { new[] { 960.0, 492 }, new[] { 1080.0, 640 }, new[] { 1920.0, 1040 }, new[] { 2560.0, 1400 } })
            {
                string n = "size_" + z[0] + "_"; if (only.Length > 0 && !Array.Exists(only, delegate (string o) { return n.StartsWith(o) || o.StartsWith("size"); })) continue;
                double zoom = Ui.ZoomFor(z[0], z[1]), was = scale; Ui.Zoom = scale = zoom; var s = New(hub, z[0] / zoom, z[1] / zoom); PagePlay.Clock = 19; s.Go("play"); Shot(s, n + "play"); s.Go("settings"); Shot(s, n + "settings"); s.Go("mods"); Shot(s, n + "mods");
                var m = (PageMods)s.PageOf("mods"); m.Side.Scroll.View.ScrollToVerticalOffset(170); Lay(s); Shot(s, n + "mods_down"); m.Side.Scroll.View.ScrollToVerticalOffset(900); Lay(s); Shot(s, n + "mods_down2");
                Gallery.Show(m, Gallery.Liked(hub)[2], null); Shot(s, n + "card"); s.CloseAll(); s.Go("save"); Shot(s, n + "save"); s.Go("online"); Shot(s, n + "online"); scale = was; Ui.Zoom = 1;
            }
        }
        // The windows of the career's and the cars' mods, with what lies behind their first page (the word "cars": only these).
        static void CarWindows(Shell s)
        {
            s.Go("mods"); var mods = (PageMods)s.PageOf("mods");
            Action<string> shot = delegate (string n) { Shot(s, n); };
            CarStats.Show(s, shot); EngineSwaps.Show(s, shot); EngineSounds.Show(s, shot); Rivals.Show(s, shot); RaceHome.Show(s, shot); PspCars.Show(s, shot); Liveries.Show(s, shot, Sheet); Seasonal.Show(s, shot); OneCarRun.Show(s, shot); Traffic.Show(s, shot); Collections.Show(s, shot); EventChanges.Show(s, shot); ShuffledCareer.Show(s, shot); NewCareer.Show(s, shot);
        }
        // The windows behind the cards for this PC (the word "pc": only these).
        static void Pc(Shell s)
        {
            Action<string> shot = delegate (string n) { Shot(s, n); };
            SaveSync.Show(s, shot);
            PhoneDash.Show(s, shot);
            SteamAdd.Show(s, shot);
            LapCompare.Show(s, shot);
        }
        // The livery editor over a sheet drawn here: choosing a texture, a few pieces, one of them held with the controller.
        public static CarSheet Sheet(int w, int h, string car, int colour)
        {
            var v = new DrawingVisual(); var line = new Pen(new SolidColorBrush(Color.FromArgb(150, 20, 24, 32)), 2);
            using (var dc = v.RenderOpen())
            {
                dc.PushTransform(new ScaleTransform(w / 512.0, h / 512.0)); dc.DrawRectangle(new SolidColorBrush(Ui.Rgb(colour)), null, new Rect(0, 0, 512, 512));
                foreach (int y in new[] { 20, 180 })
                {
                    dc.DrawGeometry(null, line, Geometry.Parse("M20," + (y + 100) + " C30," + (y + 50) + " 120," + (y + 56) + " 160," + (y + 48) + " C200," + (y + 6) + " 320," + (y + 6) + " 360," + (y + 46) + " C420," + (y + 52) + " 480," + (y + 60) + " 490," + (y + 104) + " L484," + (y + 126) + " L26," + (y + 126) + " Z"));
                    foreach (int x in new[] { 106, 404 }) dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(110, 20, 24, 32)), line, new Point(x, y + 118), 30, 30);
                    dc.DrawLine(line, new Point(256, y + 18), new Point(256, y + 126));
                }
                dc.DrawRoundedRectangle(null, line, new Rect(24, 344, 220, 150), 34, 26); dc.DrawRoundedRectangle(null, line, new Rect(268, 344, 220, 150), 34, 26);
            }
            var b = new RenderTargetBitmap(w, h, 96, 96, PixelFormats.Pbgra32); b.Render(v); b.Freeze();
            return new CarSheet { Hash = (w * 7919L + h * 31L + colour).ToString("X16"), Car = car, Time = new DateTime(2026, 12, 20, 21, 5, 0) }.Pose(b);
        }
        static void Livery(Shell s)
        {
            var all = new List<CarSheet> { Sheet(1024, 1024, "a", 0x9FB3C8), Sheet(512, 256, "a", 0x8C9099), Sheet(256, 256, "a", 0x565B66), Sheet(1024, 512, "", 0x6E7A5C) };
            new LiverySheets(s, null) { From = delegate { return all; } }.Open(); Shot(s, "mods_livery_which"); s.CloseAll();
            new LiverySheets(s, null) { From = delegate { return new List<CarSheet>(); } }.Open(); Shot(s, "mods_livery_nothing"); s.CloseAll();
            var d = new LivDoc(null, all[0]); var e = new LiveryEditor(s, d, null); e.Show(); Shot(s, "mods_livery_empty");
            var p = d.Add("stripe", new Point(520, 230), "speed"); p.W = 840; p.H = 90; p.Colour = Ui.Rgb(0xE1222B);
            p = d.Add("shape", new Point(260, 830), "star"); p.Colour = Ui.Rgb(0xFFDD2E); p.Edge = 6; p.Turn = 12;
            p = d.Add("text", new Point(740, 840), ""); d.Words(p, "NIGHT RUN", "Impact"); p.Colour = Ui.Rgb(0x14245C); p.H *= 380 / p.W; p.W = 380;
            p = d.Add("number", new Point(520, 470), "disc"); d.Words(p, "27", ""); p.W = p.H = 190;
            e.Fill(); Shot(s, "mods_livery_edit"); e.Board.On(NavKey.Ok); e.Board.On(NavKey.Ok); Shot(s, "mods_livery_hold"); s.Do(NavKey.Back);
            e.Board.Choose(d.Pieces[0]); Shot(s, "mods_livery_stripe"); Find<LivSlot>(s.Over, 1).On(NavKey.Right); Shot(s, "mods_livery_menu"); s.CloseAll();
        }
        // Sharing: what is made of races and of the save. The word "share": only these.
        static void Share(Shell s)
        {
            s.Go("mods");
            VerticalVideo.Open(s); Shot(s, "share_vertical"); s.CloseAll();
            CareerCard.Open(s); Inside(s, "share_card"); var g = Find<Segments>(s.Over, 0); if (g != null) { g.On(NavKey.Right); Shot(s, "share_card_tall"); } s.CloseAll();
        }
        // Something long on its way, stopped with an error, and finished: on the Play page and on another one.
        static void Work(Shell s)
        {
            var w = s.A.Work; var at = DateTime.Now; var v = new VersionSteps(at) { Last = 0.25 }; var b = new SetupSteps(at) { First = 0.3 };
            foreach (string l in new[] { "== Downloading the game updates from Sony (4300 MB)", "1234 MB of 4300 MB" }) v.Line(l, at);
            foreach (string l in new[] { "GT5_ESTIMATE 0 0 900 60", "Building gt5.exe (only what changed)", "[211/486] Building CXX object x.obj", "GT5_BUILD 43.0 compile" }) b.Line(l, at);
            foreach (string p in new[] { "play", "mods" })
            {
                s.Go(p);
                w.Pose(new HelperJob { TitleKey = "j.version", Bar = v }); Shot(s, p + "_version");
                w.Pose(new HelperJob { TitleKey = "j.build", Bar = b }); Shot(s, p + "_building");
                w.Pose(T.Get("fail.build")); if (p != "play") Shot(s, p + "_failed"); s.Unsay();
                w.Pose(new HelperJob { TitleKey = "j.build" }); w.Pose((HelperJob)null); w.Ready = string.Format(T.Get("ver.in"), "GT5 Master Mod 2.0.1"); Shot(s, p + "_ready"); w.Ready = "";
            }
            s.Go("play");
        }
        // Online with made-up people: the list, a party as its host and as a guest, its windows, a pink slip at each step, LAN and the player.
        static Dictionary<string, object> D(string json) { return ModTools.Json(json); }
        public static void Some(Party party)
        {
            string region, game = party.Game(out region);
            party.Take(D("{\"parties\":[" +
                "{\"code\":\"ABCDEF\",\"name\":\"Sunday endurance\",\"host\":\"Marta\",\"game\":\"" + game + "\",\"region\":\"Europe\",\"players\":3,\"slots\":8,\"play\":true,\"room\":true,\"since\":5,\"note\":\"Super GT only, 20 laps, no ramming\",\"members\":[{\"name\":\"Marta\"},{\"name\":\"Kenji_88\"},{\"hidden\":true}]}," +
                "{\"code\":\"GHJKLM\",\"name\":\"Night cruise\",\"host\":\"Luc\",\"game\":\"" + game + "\",\"region\":\"Europe\",\"players\":5,\"slots\":16,\"play\":true,\"since\":4,\"locked\":true,\"kind\":\"cruise\",\"members\":[{\"name\":\"Luc\"},{\"name\":\"Anna\"},{\"name\":\"Tomasz\"},{\"name\":\"Ines\"},{\"name\":\"Bo\"}]}," +
                "{\"code\":\"NPQRST\",\"name\":\"Karts\",\"host\":\"Rui\",\"game\":\"" + game + "\",\"region\":\"Europe\",\"players\":2,\"slots\":2,\"since\":3,\"members\":[{\"name\":\"Rui\"},{\"name\":\"Sofia\"}]}," +
                "{\"code\":\"UVWXYZ\",\"name\":\"US 450 PP\",\"host_hidden\":true,\"game\":\"US 2.17 + Master Mod 2.0.0\",\"region\":\"Americas\",\"players\":1,\"slots\":8,\"since\":2}]}"));
        }
        public static void Inside(Party party, bool host)
        {
            party.Status = D("{\"state\":\"running\",\"party\":\"Sunday endurance\",\"code\":\"ABCDEF\",\"slot\":1,\"can_kick\":" + (host ? "true" : "false") + ",\"address\":\"127.77.0.1\",\"members\":[{\"slot\":1,\"name\":\"Marta\",\"state\":\"you\",\"host\":true},{\"slot\":2,\"name\":\"Kenji_88\",\"state\":\"direct\",\"rtt_ms\":38},{\"slot\":3,\"name\":\"Tomasz\",\"state\":\"direct\",\"rtt_ms\":38}]}");
        }
        static void Online(Shell s)
        {
            var p = (PageOnline)s.PageOf("online"); var party = s.A.Party;
            p.Side.Open("parties"); Shot(s, "online_offline");
            party.Take(D("{\"parties\":[]}")); Shot(s, "online_none");
            Some(party);
            Shot(s, "online_parties"); string was = s.A.S.Get("PS3_USER_NAME"); s.A.S.Set("PS3_USER_NAME", "Marta");
            p.New(); Shot(s, "online_new"); s.CloseAll(); p.ByCode(); Shot(s, "online_code"); s.CloseAll();
            const string two = "{\"slot\":2,\"name\":\"Kenji_88\",\"state\":\"direct\",\"play\":2,\"rtt_ms\":38},{\"slot\":3,\"name\":\"Tomasz\",\"state\":\"relayed\",\"route\":\"lobby\",\"rtt_ms\":96},{\"slot\":4,\"name\":\"Ines\",\"state\":\"unreachable\",\"rtt_ms\":-1}";
            party.Status = D("{\"state\":\"running\",\"party\":\"Sunday endurance\",\"code\":\"ABCDEF\",\"slot\":1,\"can_kick\":true,\"address\":\"127.77.0.1\",\"hostcheck\":{\"state\":\"\"},\"members\":[{\"slot\":1,\"name\":\"Marta\",\"state\":\"you\",\"host\":true}," + two + "]}");
            s.RefreshAll(); Shot(s, "online_host");
            party.Status = D("{\"state\":\"running\",\"party\":\"Night cruise\",\"code\":\"GHJKLM\",\"slot\":1,\"kind\":\"cruise\",\"advice\":{\"best\":2,\"suggestion\":\"x\"},\"members\":[{\"slot\":1,\"name\":\"Marta\",\"state\":\"you\"},{\"slot\":5,\"name\":\"Luc\",\"state\":\"direct\",\"host\":true,\"play\":0,\"rtt_ms\":61}," + two + "]}");
            s.RefreshAll(); Shot(s, "online_guest"); var full = party.Status;
            party.Status = D("{\"state\":\"running\",\"party\":\"Marta's party\",\"code\":\"K7MPQ2\",\"slot\":1,\"can_kick\":true,\"members\":[{\"slot\":1,\"name\":\"Marta\",\"state\":\"you\",\"host\":true}]}");
            s.RefreshAll(); Shot(s, "online_alone"); party.Status = full; s.RefreshAll();
            var slip = PinkSlip.Open(s); Wait(200, delegate { return false; });
            var who = ModTools.Rows(D("{\"m\":[{\"slot\":1,\"name\":\"Marta\"},{\"slot\":2,\"name\":\"Kenji_88\"},{\"slot\":3,\"name\":\"Tomasz\"}]}"), "m");
            slip.Stand(null, who, 1); Shot(s, "online_slip");
            const string cars = "\"id\":\"t\",\"a\":2,\"b\":1,\"cars\":{\"1\":{\"name\":\"Mazda RX-7 Spirit R Type A (FD) '02\",\"pp\":471},\"2\":{\"name\":\"Nissan SKYLINE GT-R V-spec II Nur (R34) '02\",\"pp\":486}}";
            foreach (string st in new[] { "offered", "set", "racing", "decided", "handed", "done", "disputed" })
            {
                slip.Stand(D("{\"state\":\"" + st + "\"," + (st == "offered" ? cars.Replace("\"1\":{\"name\":\"Mazda RX-7 Spirit R Type A (FD) '02\",\"pp\":471},", "") : cars) + (st == "decided" ? ",\"winner\":2" : ",\"winner\":1") + ",\"code\":\"QWERTY\"}"), who, 1); Shot(s, "online_slip_" + st);
            }
            s.CloseAll(); party.Status = null; s.RefreshAll();
            p.Side.Open("lan"); Shot(s, "online_lan_off"); string lan = s.A.S.Get("GT5_LAN"); s.A.S.Set("GT5_LAN", "1"); p.Side.Open("lan"); Shot(s, "online_lan"); s.A.S.Set("GT5_LAN", lan);
            p.Side.Open("player"); p.Code("GT5 mods for racing 7F3K-QX2M: none", "7F3K-QX2M"); Shot(s, "online_player"); s.A.S.Set("PS3_USER_NAME", was);
            Lan.Gone = true; p.Side.Open("parties"); Shot(s, "online_need"); Lan.Gone = false; p.Side.Open("parties");
        }
        // Made-up controllers: a wheel, its pedals and a shifter, each on a USB of its own.
        public static List<DiDevice> Made()
        {
            var b = new DiDevice { Inst = Guid.NewGuid(), Name = "Example Wheel Base", Vid = 0x1234, Pid = 1, Type = 0x16, FF = true, Made = true, Ok = true, Buttons = 24, Povs = 1, Rest = new int[8] };
            b.Present[0] = true; b.Axis[0] = 41000; b.Rest[0] = 32768; b.Btn[1] = true;
            var p = new DiDevice { Inst = Guid.NewGuid(), Name = "Example Pedals", Vid = 0x1234, Pid = 2, Type = 0x1C, Made = true, Ok = true, Rest = new int[8] };
            for (int a = 0; a < 3; a++) p.Present[a] = true;
            p.Axis[1] = 21000; p.Axis[2] = 47000;
            var h = new DiDevice { Inst = Guid.NewGuid(), Name = "Example H-Shifter", Vid = 0x1234, Pid = 3, Type = 0x14, Made = true, Ok = true, Buttons = 8, Rest = new int[8] };
            h.Btn[2] = true;
            return new List<DiDevice> { b, p, h };
        }
        static void Parts(Shell s, Side side, string name) { foreach (string p in side.Tabs.ConvertAll(delegate (Tab t) { return t.Id; })) { side.Open(p); Shot(s, name + "_" + p); } }
        // Keyboard, controller and wheel, every part of them, and waiting for a key and for a pedal.
        static void Controls(Shell s)
        {
            var S1 = s.A.S; string[] keep = { "PS3_KEYS", "PS3_WHEEL_MODEL", "PS3_WHEEL_PEDAL_DEVICE", "PS3_WHEEL_PEDALS", "PS3_WHEEL_SHIFTER_DEVICE" }; var was = new List<string>(); foreach (string k in keep) was.Add(S1.Get(k));
            S1.Set("PS3_KEYS", "cross:Z/K,select:none"); S1.Set("PS3_WHEEL_MODEL", "dfgt"); S1.Set("PS3_WHEEL_PEDAL_DEVICE", "Example Pedals"); S1.Set("PS3_WHEEL_PEDALS", "throttle=Z,brake=Y"); S1.Set("PS3_WHEEL_SHIFTER_DEVICE", "Example H-Shifter");
            var keys = KeysPart.Open(s.A); Parts(s, keys.Side, "keys"); keys.Side.Open("driving"); s.Do(NavKey.Right); s.Do(NavKey.Down); s.Do(NavKey.Ok); Shot(s, "keys_wait"); s.Do(NavKey.Back); s.MouseTakesOver(); s.CloseAll();
            var pad = PadPart.Open(s.A); Parts(s, pad.Side, "pad"); s.CloseAll();
            S1.Set("GT5_MUSIC_FINISH_DIR", "music\\Races"); S1.Set("GT5_MUSIC_MENU_DIR", "F:\\Music\\Jazz"); S1.Set("GT5_MUSIC_TUNING_KEEP", "1");
            var mus = MusicPart.Open(s.A); Parts(s, mus.Side, "music"); s.CloseAll(); foreach (string k in new[] { "GT5_MUSIC_FINISH_DIR", "GT5_MUSIC_MENU_DIR", "GT5_MUSIC_TUNING_KEEP" }) S1.Set(k, "");
            WheelPart.Made = Made();
            var w = WheelPart.Open(s.A); Parts(s, w.Side, "wheel"); w.Side.Open("main"); w.Work.Begin("throttle"); Shot(s, "wheel_wait"); w.Work.Stop(); s.CloseAll();
            WheelPart.Made = null; for (int i = 0; i < keep.Length; i++) S1.Set(keep[i], was[i]);
        }
        // Edit save: every part, the pages of Cars and of Trophies, and what opens out of them.
        static void Edit(Shell s)
        {
            var w = SaveEdit.Open(s, null);
            foreach (string p in w.Side.Tabs.ConvertAll(delegate (Tab t) { return t.Id; }))
            {
                w.Side.Open(p); Shot(s, "edit_" + p);
                if (p == "trophies") { var g = Find<Segments>(s.Over, 0); if (g != null) { g.On(NavKey.Right); Shot(s, "edit_trophies_2"); } }
                if (p != "cars") continue;
                var one = Find<BigList>(s.Over, 0); if (one != null) { one.On(NavKey.Down); one.On(NavKey.Ok); Wait(100, delegate { return false; }); Shot(s, "edit_car"); s.Close(s.Last); }
                for (int i = 1; ; i++)
                {
                    var l = Find<BigList>(s.Over, 0);
                    if (i < 3 && l != null) { l.OpenMenu(); Shot(s, "edit_cars_" + i + "m"); s.Close(s.Last); }
                    if (i < 3 && l != null)
                    {
                        l.SelectAll(); Shot(s, "edit_cars_" + i + "s"); l.OpenMenu(); Shot(s, "edit_cars_" + i + "sm"); s.Close(s.Last);
                        l.Many()[0].Do(); Shot(s, "edit_cars_" + i + "sr"); s.Close(s.Last); l.EndSelecting();
                    }
                    if (i == 3 && l != null) { l.On(NavKey.Down); l.On(NavKey.Down); l.On(NavKey.Down); l.On(NavKey.Down); l.On(NavKey.Ok); Shot(s, "edit_cars_3w"); s.Close(s.Last); }
                    if (i == 4) break;
                    var g = Find<Segments>(s.Over, i == 3 ? 1 : 0); if (g == null) break; g.On(NavKey.Right); Wait(100, delegate { return false; }); Shot(s, "edit_cars_" + (i + 1));
                }
            }
            s.CloseAll();
        }
        // A window in the window: as it opens, and each of its parts.
        static void Inside(Shell s, string name)
        {
            Wait(300, delegate { return false; });
            Shot(s, name);
            Lay(s);
            var l = new List<Side>(); Collect(s.Over, l);
            if (l.Count == 0) return;
            var ids = l[l.Count - 1].Tabs.ConvertAll(delegate (Tab t) { return t.Id; }); string first = l[l.Count - 1].At;
            for (int i = 0; i < ids.Count; i++)
            {
                if (ids[i] == first) continue;
                l[l.Count - 1].Open(ids[i]); Shot(s, name + "_" + ids[i].Replace(' ', '-').Replace('*', 'x').Replace('/', '-'));
            }
        }
        public static T1 Find<T1>(DependencyObject at, int skip) where T1 : class
        {
            var l = new List<T1>(); Collect(at, l); return l.Count > skip ? l[skip] : null;
        }
        public static void Collect<T1>(DependencyObject at, List<T1> into) where T1 : class
        {
            var t = at as T1; if (t != null) into.Add(t);
            for (int i = 0, n = VisualTreeHelper.GetChildrenCount(at); i < n; i++) Collect(VisualTreeHelper.GetChild(at, i), into);
        }

        public static void Shot(Shell s, string name)
        {
            if (only.Length > 0 && !Array.Exists(only, delegate (string o) { return name.StartsWith(o); })) return;
            Lay(s);
            string file = Path.Combine(dir, "launcher_" + name + (lang == "" ? "" : "." + lang) + ".png");
            Save(s, file);
            Count++;
            if (!check) return;
            foreach (string f in Look(s)) { Bad++; found.Append(Path.GetFileName(file)).Append(": ").Append(f).Append("\r\n"); }
        }
        static void Save(FrameworkElement e, string file)
        {
            var b = new RenderTargetBitmap((int)Math.Round(e.Width * scale), (int)Math.Round(e.Height * scale), 96 * scale, 96 * scale, PixelFormats.Pbgra32);
            b.Render(e);
            var p = new PngBitmapEncoder(); p.Frames.Add(BitmapFrame.Create(b));
            using (var f = File.Create(file)) p.Save(f);
        }

        // -- looking a picture over --
        class Word { public string Text; public Rect At; public FrameworkElement By; public int Layer; }
        // Text that doesn't fit its place, or lies on other text. What scrolls out of sight or is covered by a menu doesn't count.
        public static List<string> Look(Shell s)
        {
            var l = new List<string>();
            var words = new List<Word>();
            Words(s, s, new Rect(0, 0, s.ActualWidth, s.ActualHeight), words, 0);
            foreach (var w in words)
            {
                var t = w.By as TextBlock;
                if (t != null && t.TextWrapping == TextWrapping.NoWrap && !(t.ToolTip is string && (string)t.ToolTip == t.Text))      // (a car's long name: whole in its tip)
                {
                    var m = new TextBlock { Text = t.Text, FontSize = t.FontSize, FontFamily = t.FontFamily, FontWeight = t.FontWeight, FontStretch = t.FontStretch };
                    m.Measure(new Size(double.PositiveInfinity, double.PositiveInfinity));
                    if (m.DesiredSize.Width > t.ActualWidth + 1) l.Add("cut off: \"" + t.Text + "\" needs " + m.DesiredSize.Width.ToString("0") + ", has " + t.ActualWidth.ToString("0"));
                }
                if (w.At.Left < -1 || w.At.Right > s.ActualWidth + 1) l.Add("outside: \"" + w.Text + "\"");
            }
            for (int i = 0; i < words.Count; i++)
                for (int k = i + 1; k < words.Count; k++)
                {
                    if (words[i].Layer != words[k].Layer) continue;
                    Rect r = Rect.Intersect(words[i].At, words[k].At);
                    if (!r.IsEmpty && r.Width > 2 && r.Height > 3) l.Add("on each other: \"" + words[i].Text + "\" and \"" + words[k].Text + "\"");
                }
            return l;
        }
        static void Words(DependencyObject at, Shell root, Rect clip, List<Word> into, int layer)
        {
            var u = at as UIElement;
            if (u != null && (u.Visibility != Visibility.Visible || u.Opacity < 0.05)) return;
            if (at == root.Over) layer = 1;
            var fe = at as FrameworkElement;
            if (at is ScrollViewer || (fe != null && fe.ClipToBounds && fe is Grid)) { Rect r = Ui.Where(fe, root); var over = VisualTreeHelper.GetParent(at) as Scroll; if (over != null && over.Above > 0 && over.Above < r.Height) r = new Rect(r.X, r.Y + over.Above, r.Width, r.Height - over.Above); if (!r.IsEmpty) clip = Rect.Intersect(clip, r); }
            var t = at as TextBlock; var b = at as TextBox;
            if ((t != null && t.Text != "") || (b != null && b.Text != ""))
            {
                Rect r = Ui.Where(fe, root);
                if (t != null && t.TextAlignment == TextAlignment.Left && t.TextWrapping == TextWrapping.NoWrap) r.Width = Math.Min(r.Width, t.DesiredSize.Width);
                if (!r.IsEmpty && clip.Contains(new Point(r.Left + r.Width / 2, r.Top + r.Height / 2))) into.Add(new Word { Text = t != null ? t.Text : b.Text, At = r, By = fe, Layer = layer });
                return;
            }
            for (int i = 0, n = VisualTreeHelper.GetChildrenCount(at); i < n; i++) Words(VisualTreeHelper.GetChild(at, i), root, clip, into, at == root.Over ? 1 + i : layer);      // each window lies over the one before
        }
    }
}
