// Mods > Vertical video: the clips of the last races (Highlights) and the videos the player recorded, as tall ones for phones. vertical.py
// makes them, beside the others in screenshots\vertical.
using System;
using System.Collections.Generic;
using System.IO;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    static class VerticalVideo
    {
        const int Most = 60;
        class Video { public string File, Name, Made; public DateTime At; public long Size; }

        static string Dir(Hub A, string key, string own) { string d = A.S.Get(key).Trim(); return Path.Combine(A.P.Gt5, d == "" ? own : d); }
        // A clip's name ends with what it shows (gt5_highlights.cpp).
        static string NameOf(string file)
        {
            string k = Path.GetFileNameWithoutExtension(file); k = k.Substring(k.LastIndexOf('_') + 1);
            return Array.IndexOf(new[] { "overtake", "fight", "contact", "corner", "finish" }, k) >= 0 ? T.Get("vv." + k) : T.Get("vv.video");
        }
        static List<Video> All(Hub A)
        {
            var l = new List<Video>(); string shots = Dir(A, "GT5_SHOT_DIR", "screenshots"), films = Dir(A, "GT5_REC_DIR", Path.Combine("screenshots", "replays"));
            Action<string> take = delegate (string dir)
            {
                try
                {
                    if (!Directory.Exists(dir)) return;
                    foreach (string f in Directory.GetFiles(dir, "*.mp4"))
                    {
                        var i = new FileInfo(f);
                        if (i.Length > 1000) l.Add(new Video { File = f, Name = NameOf(f), At = i.LastWriteTime, Size = i.Length, Made = Path.Combine(shots, "vertical", i.Name) });
                    }
                }
                catch { }
            };
            take(Path.Combine(shots, "clips"));
            try { if (Directory.Exists(films)) foreach (string d in Directory.GetDirectories(films)) take(d); } catch { }
            l.Sort(delegate (Video a, Video b) { int c = b.At.CompareTo(a.At); return c != 0 ? c : string.CompareOrdinal(b.File, a.File); });
            if (l.Count > Most) l.RemoveRange(Most, l.Count - Most);
            return l;
        }
        static string Size(long b) { return Math.Max(1, (b + (1 << 19)) >> 20) + " " + T.Get("unit.mb"); }

        public static void Open(Shell s)
        {
            var A = s.A; var p = new RowList(); bool open = true; Action read = null; string theme = A.S.Get("GT5_HUD_THEME");
            // On where GT5's own display is on and stands where GT5 has it.
            var hud = new OnOff(A.S.Get("GT5_HUD_LAYOUT") == "" && A.S.Get("GT5_HUD_HIDDEN") != "1" && (theme == "" || theme == "gt5" || theme == "clean"), T.Get("on"), T.Get("off"));
            var top = new RowList { Margin = new Thickness(12, 0, 12, 10) }; top.Add(T.Get("vv.hud"), null, hud);
            var none = new Grid(); var list = new Scroll(p); var body = new Grid(); body.Children.Add(list); body.Children.Add(none);
            read = delegate
            {
                p.Children.Clear(); none.Children.Clear(); var all = All(A);
                foreach (var x in all)
                {
                    var v = x; bool made = File.Exists(v.Made);
                    var b = made ? new Btn(T.Get("b.open"), Look2.Plain, delegate { Hub.Open(v.Made); }) : new Btn(T.Get("b.make"), Look2.Plain, delegate { Make(s, v, hud.S.Value); });
                    p.Add(v.Name, v.At.ToString("g") + "   " + Size(v.Size), new WithMenu(new Buttons(b), delegate
                    {
                        var m = new List<Entry> { new Entry(T.Get("vv.first"), delegate { Hub.Open(v.File); }), new Entry(T.Get("b.folder"), delegate { Files2.Show(made ? v.Made : v.File); }) };
                        if (made) m.Add(new Entry(T.Get("vv.again"), delegate { Make(s, v, hud.S.Value); }));
                        m.Add(new Entry(T.Get("b.delete"), delegate { s.Ask(string.Format(T.Get("vv.delete"), v.Name), null, T.Get("b.delete"), T.Get("b.cancel"), delegate { Delete(A, v); s.Close(s.Last); if (open) read(); }, null); }));
                        return m;
                    }));
                }
                if (all.Count == 0) none.Children.Add(new Nothing(T.Get("vv.none"), null));
                top.Visibility = all.Count == 0 ? Visibility.Collapsed : Visibility.Visible;
                s.Settle();
            };
            read();
            var d = new DockPanel(); DockPanel.SetDock(top, Dock.Top); d.Children.Add(top); d.Children.Add(body);
            s.Sheet2(T.Get("vv.title"), d, 760, 520, delegate { open = false; });
        }
        static void Delete(Hub A, Video v)
        {
            if (A.Look && !A.Writes) return;
            try { File.Delete(v.File); if (File.Exists(v.Made)) File.Delete(v.Made); } catch (Exception e) { A.Say(e.Message); }
        }
        static void Make(Shell s, Video v, bool hud)
        {
            var A = s.A; if (!A.Free()) return;
            var j = new HelperJob { TitleKey = "vv.title", Script = A.Script("vertical.ps1"), Log = "vertical" };
            j.Args.AddRange(new[] { "-Video", v.File, "-Hud", hud ? "on" : "off", "-Out", v.Made });
            j.Ended = delegate (bool ok) { try { if (File.Exists(v.Made + ".part.mp4")) File.Delete(v.Made + ".part.mp4"); } catch { } if (ok) Files2.Show(v.Made); };
            s.CloseAll(); A.Run(j);
        }
    }
}
