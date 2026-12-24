// The player's own music: which folder plays where (GT5_MUSIC_*_DIR), and all of it as a small file for others (MusicLayout, without a song in it).
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    class MusicPart
    {
        // Text, the folder's switch, what plays without one, and the switch that keeps the music of the menus on there.
        static readonly string[][] Races = {
            new[] { "mu.race", "GT5_MUSIC_RACE_DIR", "mu.all", "" }, new[] { "mu.pre", "GT5_MUSIC_PRERACE_DIR", "mu.asmenus", "" },
            new[] { "mu.post", "GT5_MUSIC_POSTRACE_DIR", "mu.asmenus", "" }, new[] { "mu.finish", "GT5_MUSIC_FINISH_DIR", "mu.asrace", "" } };
        static readonly string[][] Menus = {
            new[] { "mu.menus", "GT5_MUSIC_MENU_DIR", "mu.all", "" }, new[] { "mu.slide", "GT5_MUSIC_SLIDESHOW_DIR", "mu.all", "" },
            new[] { "mu.dealer", "GT5_MUSIC_DEALER_DIR", "original", "GT5_MUSIC_DEALER_KEEP" }, new[] { "mu.used", "GT5_MUSIC_USEDCAR_DIR", "original", "GT5_MUSIC_USEDCAR_KEEP" },
            new[] { "mu.tuning", "GT5_MUSIC_TUNING_DIR", "original", "GT5_MUSIC_TUNING_KEEP" }, new[] { "GT Auto", "GT5_MUSIC_GTAUTO_DIR", "original", "GT5_MUSIC_GTAUTO_KEEP" },
            new[] { "mu.reward", "GT5_MUSIC_REWARD_DIR", "original", "GT5_MUSIC_REWARD_KEEP" } };
        const string Filter = "GT5 (*.txt)|*.txt";
        readonly Hub A; readonly Shell s; public readonly Side Side;
        string Base { get { return MusicLayout.Base(A.P.Gt5, A.S.Get("GT5_MUSIC_DIR")); } }

        public static MusicPart Open(Hub A) { return new MusicPart(A); }
        MusicPart(Hub a)
        {
            A = a; s = a.Shell;
            Side = new Side(216, new Thickness(-14, 0, 28, 0), new Thickness(0, -4, 0, 0));
            Side.Part("races", T.Get("mu.races")); Side.Part("menus", T.Get("mu.menus"));
            Side.Fill = Fill;
            var p = new StackPanel { Margin = new Thickness(6, 18, 0, 0), HorizontalAlignment = HorizontalAlignment.Left };
            foreach (var b in new[] { new Btn(T.Get("b.folder"), Look2.Text, delegate { A.OpenFolder(Base); }), new Btn(T.Get("mu.change"), Look2.Text, Change),
                                      new Btn(T.Get("b.import"), Look2.Text, Import), new Btn(T.Get("b.export"), Look2.Text, Export) }) { b.HorizontalAlignment = HorizontalAlignment.Left; p.Children.Add(b); }
            Side.AtLeft(p);
            var box = new Grid(); box.Children.Add(Side);
            s.Sheet2(T.Get("mu.title"), box, 1000, 560, null);
            Side.Open("races"); s.Put(Side.Tab, s.ByKeys);
        }

        // How settings.bat names a folder: one inside the music folder the way that one is named, another with its whole path.
        public static string Name(string gt5, string dirSetting, string folder)
        {
            string b = MusicLayout.Base(gt5, dirSetting).TrimEnd('\\'), set = (dirSetting ?? "").Trim(), f = folder.TrimEnd('\\');
            if (set == "") set = "music";
            return f.StartsWith(b + "\\", StringComparison.OrdinalIgnoreCase) ? set.TrimEnd('\\', '/') + f.Substring(b.Length) : f;
        }
        string Full(string v) { try { return Path.GetFullPath(Path.IsPathRooted(v) ? v : Path.Combine(A.P.Gt5, v)).TrimEnd('\\'); } catch { return v; } }

        void Fill(string part)
        {
            var here = new List<string>();
            if (A.Look) here.AddRange(new[] { Path.Combine(Base, "Menus"), Path.Combine(Base, "Races") });
            else try { here.AddRange(Directory.GetDirectories(Base)); } catch { }
            here.Sort(StringComparer.CurrentCultureIgnoreCase);
            foreach (var x in part == "races" ? Races : Menus)
            {
                string key = x[1], keep = x[3], now = A.S.Get(key).Trim(); bool kept = keep != "" && A.S.Get(keep) == "1";
                var names = new List<string> { T.Get(x[2]) }; var at = new List<string> { "" };
                if (keep != "") { names.Add(T.Get("mu.asmenus")); at.Add("keep"); }
                foreach (string d in here) { names.Add(Path.GetFileName(d)); at.Add(d); }
                int i = 0;
                if (kept) i = 1;
                else if (now != "")
                {
                    string f = Full(now); i = at.FindIndex(delegate (string d) { return d.Equals(f, StringComparison.OrdinalIgnoreCase); });
                    if (i < 0) { i = names.Count; names.Add(f); at.Add(f); }
                }
                names.Add(T.Get("mu.other")); at.Add("other");
                var dr = new Drop(names.ToArray(), i, ""); int was = i;
                dr.Changed += delegate (int n)
                {
                    string to = at[n];
                    if (to == "other") { to = A.Look ? null : Files2.Folder(Base); if (to == null) { dr.Chosen = was; return; } }
                    Set(key, keep, to);
                };
                var r = Side.Add(key, x[0].StartsWith("mu.") ? T.Get(x[0]) : x[0], null, dr);
                r.Changed = i > 0; r.Undo = delegate { Set(key, keep, ""); };
                if (key != "GT5_MUSIC_FINISH_DIR" || now == "") continue;
                var line = new OnOff(A.S.Get("GT5_MUSIC_FINISH_AT") == "line", T.Get("on"), T.Get("off"));
                line.S.Changed += delegate (bool on) { A.S.Set("GT5_MUSIC_FINISH_AT", on ? "line" : ""); A.Save(); Side.Again(); };
                var q = Side.Add("line", T.Get("mu.line"), null, line);
                q.Changed = A.S.Get("GT5_MUSIC_FINISH_AT") != ""; q.Undo = delegate { A.S.Set("GT5_MUSIC_FINISH_AT", ""); A.Save(); Side.Again(); };
            }
        }
        void Set(string key, string keep, string to)
        {
            if (keep != "") A.S.Set(keep, to == "keep" ? "1" : "");
            A.S.Set(key, to == "" || to == "keep" ? "" : Name(A.P.Gt5, A.S.Get("GT5_MUSIC_DIR"), to));
            A.Save(); Side.Again();
        }
        void Change()
        {
            if (A.Look) return;
            string to = Files2.Folder(Base); if (to == null) return;
            string own = Path.Combine(A.P.Gt5, "music");
            A.S.Set("GT5_MUSIC_DIR", to.TrimEnd('\\').Equals(own, StringComparison.OrdinalIgnoreCase) ? "" : to); A.Save(); Side.Again();
        }
        void Export()
        {
            if (A.Look) return;
            string to = Files2.Save(Filter, "music_layout.txt"); if (to == null) return;
            int outside;
            try { File.WriteAllText(to, MusicLayout.Text(A.S.Get, A.P.Gt5, out outside), new UTF8Encoding(false)); } catch { A.Say(T.Get("e.oops")); }
        }
        void Import()
        {
            if (A.Look) return;
            string from = Files2.One(Filter); if (from == null) return;
            string text; try { text = File.ReadAllText(from, Encoding.UTF8); } catch { A.Say(T.Get("e.oops")); return; }
            var r = MusicLayout.Apply(text, A.S.Get, A.S.Set, A.P.Gt5);
            if (!r.Ok) { A.Say(T.Get("mu.not")); return; }
            A.Save(); Side.Again();
            if (r.Made.Count > 0) A.OpenFolder(Base);              // the folders it made, for the songs
        }
    }
}
