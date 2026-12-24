// "?" > Game version: which of Sony's versions of the game is here, another one, and packages of the player's own.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text.RegularExpressions;

namespace Gt5Launcher
{
    // What game_version.ps1 -Show says: title=, installed= ("unknown": an update that names no version), mod=, then version=<v> mb=<to download> for each.
    class GameVersions
    {
        public string Title = "", Installed = ""; public bool Mod;
        public readonly List<string> All = new List<string>();
        public readonly Dictionary<string, long> Mb = new Dictionary<string, long>();
        public static GameVersions Read(string text)
        {
            var g = new GameVersions();
            foreach (string raw in (text ?? "").Split('\n'))
            {
                string l = raw.Trim();
                if (l.StartsWith("title=")) g.Title = l.Substring(6);
                else if (l.StartsWith("installed=")) g.Installed = l.Substring(10);
                else if (l.StartsWith("mod=")) g.Mod = l.Substring(4) == "1";
                else
                {
                    var m = Regex.Match(l, @"^version=([\d.]+) mb=(\d+)");
                    if (m.Success) { g.All.Add(m.Groups[1].Value); g.Mb[m.Groups[1].Value] = long.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture); }
                }
            }
            return g;
        }
        public static string Plain(string v) { return v.StartsWith("0") ? v.Substring(1) : v; }
        // The versions the port was tried with, and the one that is here. The others in between: game_version.ps1 -To.
        public List<string> Offered()
        {
            return All.FindAll(delegate (string v) { return v == Installed || Array.IndexOf(VersionChange.Tried, Plain(v)) >= 0; });
        }
        public string Region()
        {
            switch (Title)
            {
                case "BCES00569": return T.Get("ver.europe");
                case "BCUS98114": return T.Get("ver.america");
                case "BCAS20108": return T.Get("ver.asia");
                case "BCJS30001": return T.Get("ver.japan");
            }
            return Title;
        }
    }

    static class VersionPart
    {
        public static void Open(Hub A)
        {
            var s = A.Shell;
            if (!A.Look && (!A.Free() || A.Version.Unfinished("cut"))) return;
            var p = new RowList(); Layer l = null; bool open = true;
            Action<GameVersions> show = null;
            show = delegate (GameVersions g)
            {
                if (!open) return;
                p.Children.Clear();
                var can = g.Offered(); Value v;
                // Over a version that a mod of the game's files needs, no other goes: the mod is taken out first, under Mods.
                string ver, mod = g.Mod ? A.Mods.GameModName(out ver) : "";
                if (g.Mod || can.Count < 2) v = new Fact((g.Installed == "" || g.Installed == "unknown" ? "?" : GameVersions.Plain(g.Installed)) + (mod == "" || mod == "?" ? "" : " + " + mod));
                else
                {
                    var names = new List<string>(); foreach (string x in can) names.Add(GameVersions.Plain(x));
                    var sg = new Segments(names.ToArray(), can.IndexOf(g.Installed)); v = sg;
                    sg.Changed += delegate (int i)
                    {
                        string to = can[i]; long mb; g.Mb.TryGetValue(to, out mb);
                        sg.Chosen = can.IndexOf(g.Installed);
                        int mins = A.Up.Minutes;
                        string text = (mb > 0 ? string.Format(T.Get("ver.mb"), mb.ToString("N0", CultureInfo.CurrentCulture)) : "") + (mb > 0 && mins > 0 ? "\n" : "") + (mins > 0 ? Updater.Span(mins) : "");
                        s.Ask(string.Format(T.Get("vc.to"), GameVersions.Plain(to)), text == "" ? null : text, T.Get("b.change"), T.Get("b.cancel"), delegate { s.Close(l); A.Version.To(GameVersions.Plain(to), null); }, null);
                    };
                }
                p.Add(T.Get("ver.row"), g.Region(), v);
                p.Add("DLC", null, new Buttons(new Btn(T.Get("b.install"), Look2.Plain, delegate
                {
                    var f = A.Look ? null : Files2.Open("PS3 (*.pkg)|*.pkg", true);
                    if (f == null || f.Length == 0) return;
                    s.Close(l); A.Version.Packages(f);
                })));
                s.Settle();
            };
            l = s.Sheet2(T.Get("h.version"), p, 620, -300, delegate { open = false; });
            if (A.Look) { show(GameVersions.Read(Made)); return; }
            var first = new GameVersions { Title = "", Installed = A.Version.Now };
            show(first);
            A.Up.WantMinutes();
            A.Version.Show(delegate (GameVersions g) { show(g.All.Count == 0 && g.Installed == "" ? first : g); });
        }
        public const string Made = "title=BCES00569\ninstalled=02.11\nmod=0\nversion=01.00 mb=0\nversion=01.05 mb=608\nversion=02.01 mb=2801\nversion=02.11 mb=0\nversion=02.17 mb=94";
    }
}
