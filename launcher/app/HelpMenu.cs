// The small menu behind "?".
using System;
using System.Collections.Generic;
using System.IO;
using System.Windows;

namespace Gt5Launcher
{
    static class HelpMenu
    {
        public static void Open(Shell s)
        {
            var A = s.A;
            var l = new List<Entry>();
            l.Add(new Entry(T.Get("h.report"), A.Report.Save));
            l.Add(new Entry(T.Get("h.problem"), delegate { Hub.Open(Hub.Web + "/issues/new/choose"); }));
            l.Add(new Entry("Discord", delegate { Hub.Open(Hub.Discord); }));
            l.Add(new Entry(T.Get("h.new"), delegate { Hub.Open(Hub.Web + "/releases"); }));
            l.Add(null);
            l.Add(new Entry(T.Get("h.version"), delegate { OpenParts.Open(A, "version"); }));
            string before = A.Up.Before();
            if (before != "") l.Add(new Entry(string.Format(T.Get("h.back"), Updater.Say(before)), delegate { s.Ask(string.Format(T.Get("h.back"), Updater.Say(before)), null, T.Get("b.ok"), T.Get("b.cancel"), delegate { A.Up.Run("-Back"); }, null); }));
            l.Add(new Entry(T.Get("h.tests"), delegate { A.TestBuilds = !A.TestBuilds; }, delegate { return T.Get(A.TestBuilds ? "on" : "off"); }));
            l.Add(null);
            l.Add(new Entry(T.Get("h.folders"), delegate { Folders(s); }));
            l.Add(new Entry(T.Get("h.reset"), delegate { s.Ask(T.Get("h.reset"), null, T.Get("b.reset"), T.Get("b.cancel"), delegate { OpenParts.Open(A, "reset"); }, null); }));
            s.OpenMenu(Ui.Where(s.HelpBtn, s), 250, l);
        }
        static void Folders(Shell s)
        {
            var A = s.A; var l = new List<Entry>();
            string g = A.P.Gt5;
            foreach (var f in new[] { new[] { "f.game", A.P.Root ?? g }, new[] { "f.shots", Path.Combine(g, "screenshots") }, new[] { "f.photos", Path.Combine(g, "photos") }, new[] { "f.music", Path.Combine(g, "music") },
                                      new[] { "f.mods", A.P.Mods }, new[] { "f.saves", Path.Combine(g, "save_backups") }, new[] { "f.logs", A.P.Logs } })
            {
                string dir = f[1];
                l.Add(new Entry(T.Get(f[0]), delegate { A.OpenFolder(dir); }));
            }
            l.Add(null);
            if (A.Move.HasOld) l.Add(new Entry(T.Get("move.old"), delegate { A.Move.Old(false); })); else l.Add(new Entry(T.Get("move"), A.Move.Move));
            s.OpenMenu(Ui.Where(s.HelpBtn, s), 250, l);
        }
    }
}
