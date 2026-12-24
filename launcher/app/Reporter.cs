// The report a player can save (Reports.cs makes it) and the page it is sent in on. Nothing is ever sent by the launcher.
using System;
using System.Diagnostics;
using System.IO;
using System.Threading;

namespace Gt5Launcher
{
    class Reporter
    {
        readonly Hub A;
        bool busy;
        public Reporter(Hub a) { A = a; }

        // One ZIP on the desktop, shown in Explorer; page: then GitHub's form with a title, the version and the PC's parts in it.
        public void Make(RunVerdict v) { Make(v, true); }
        public void Save() { Make(null, false); }
        void Make(RunVerdict v, bool page)
        {
            if (busy) return;
            busy = true;
            var P = A.P;
            var th = new Thread(delegate ()
            {
                string zip = null, url = null;
                try { if (v == null) v = ProblemReport.LastRun(P); zip = ProblemReport.Save(P, v, null, null); if (page) url = ProblemReport.IssueUrl(P, v, A.Gpu); } catch { }
                A.Later(delegate
                {
                    busy = false;
                    if (zip == null) { A.Say(T.Get("e.report")); return; }
                    v.Used = true; v.Zip = Path.GetFileName(zip);
                    ProblemReport.MarkSeen(P, v);
                    ProblemReport.Log(P, "report: saved as " + v.Zip + (page ? "; the report page was opened" : ""));
                    A.Game.Forget();
                    // Explorer first, the page after it: the browser comes out on top, the ZIP ready to drag onto it.
                    Outside.Show(zip);
                    if (url != null) Hub.Open(url);
                });
            });
            th.IsBackground = true; th.Start();
        }
    }
}
