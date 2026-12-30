// Add to Steam: this launcher in Steam's list, with pictures of its own, and out of it again. GT5\scripts\steam_add.py does it.
using System;
using System.Collections.Generic;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    static class SteamAdd
    {
        const string Py = "steam_add.py";
        static Shell S; static Border place;

        public static void Open(Shell s)
        {
            S = s; place = new Border { MinHeight = 330 };
            s.Sheet2(T.Get("sm"), place, 580, -500, delegate { place = null; });
            s.A.Saves.Ask(Py, new[] { "status" }, delegate (Answer a) { if (a.Ok) Stand(ModTools.Str(a.R, "state")); else if (a.Why != "look") s.A.Say(Line(a)); });
        }
        static void Stand(string state)
        {
            if (place == null) return;
            var l = new RowList();
            var pic = Picture();
            if (pic != null) l.Children.Add(new Border { Height = 235, CornerRadius = new CornerRadius(8), Background = new ImageBrush(pic) { Stretch = Stretch.UniformToFill }, Margin = new Thickness(0, 0, 0, 14) });
            bool some = state == "on" || state == "part"; var b = new List<Btn>();
            if (state != "on" && state != "none") b.Add(new Btn(T.Get("b.add"), Look2.Main, delegate { Do("add"); }));
            if (some) b.Add(new Btn(T.Get("b.remove"), Look2.Plain, delegate { Do("remove"); }));
            l.Add("Steam", T.Get(state == "none" ? "sm.f.nosteam" : some ? "sm.in" : "sm.out"), b.Count == 0 ? null : new Buttons(b.ToArray()));
            bool keys = S.ByKeys; place.Child = l; S.Settle();
            var stops = new List<Stop>(); Ui.Stops(l, stops);
            if (S.Layers <= 1 && stops.Count > 0) S.Put(stops[0], keys);
        }
        static void Do(string what)
        {
            var A = S.A;
            A.Saves.Change(Py, new[] { what }, delegate (Answer a) { string st = ModTools.Str(a.R, "state"); Stand(st); A.Say(T.Get(st == "off" ? "sm.gone" : "sm.done")); }, null, delegate (Answer a) { if (a.Why == "look") return false; A.Say(Line(a)); return true; });
        }
        static string Line(Answer a) { string w = a.Why == "nouser" ? "nosteam" : a.Why; return T.Has("sm.f." + w) ? T.Get("sm.f." + w) : SaveWork.Line(a); }
        static ImageSource Picture()
        {
            foreach (string dir in new[] { S.A.P.Root, System.IO.Path.GetDirectoryName(S.A.P.Root) ?? "" })
                try
                {
                    string f = System.IO.Path.Combine(dir, "launcher", "steam", "wide.png"); if (!File.Exists(f)) continue;
                    var i = new BitmapImage(); i.BeginInit(); i.CacheOption = BitmapCacheOption.OnLoad; i.UriSource = new Uri(f); i.EndInit(); i.Freeze(); return i;
                }
                catch (Exception) { }
            return null;
        }

        // For the pictures.
        public static void Show(Shell s, Action<string> shot)
        {
            foreach (string st in new[] { "off", "on", "part", "none" }) { Open(s); Stand(st); shot("steam_" + st); s.CloseAll(); }
        }
    }
}
