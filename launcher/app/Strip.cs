// Work in progress, at the bottom of every page but Play (there the PLAY button shows it): what, how far, a cross to stop it. It goes when
// the work is done; when it failed it stays with one sentence until it is closed.
using System;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    class Strip : Grid
    {
        readonly Shell shell;
        readonly TextBlock name, doing;
        readonly Border fill, rail;
        readonly IconBtn cross;
        readonly Btn log;
        string failed;                       // the sentence, while it stands
        public Strip(Shell s)
        {
            shell = s; Height = 56; Background = Ui.Side; Visibility = Visibility.Collapsed;
            rail = new Border { Height = 2, Background = Ui.Off, VerticalAlignment = VerticalAlignment.Top }; Children.Add(rail);
            fill = new Border { Height = 2, Background = Ui.Red, VerticalAlignment = VerticalAlignment.Top, HorizontalAlignment = HorizontalAlignment.Left }; Children.Add(fill);
            var d = new DockPanel { Margin = new Thickness(28, 0, 18, 0), LastChildFill = true }; Children.Add(d);
            cross = new IconBtn(Ui.Cross, T.Get("b.cancel"), 40, Cross); DockPanel.SetDock(cross, Dock.Right); d.Children.Add(cross);
            log = new Btn(T.Get("b.log"), Look2.Plain, delegate { if (shell.A.Work.LogPath != null) Hub.Open(shell.A.Work.LogPath); }) { Margin = new Thickness(12, 0, 8, 0) }; DockPanel.SetDock(log, Dock.Right); d.Children.Add(log);
            name = Ui.Bold("", 14, Ui.Text); name.Margin = new Thickness(0, 0, 14, 0); DockPanel.SetDock(name, Dock.Left); d.Children.Add(name);
            doing = Ui.Label("", 14, Ui.Dim); d.Children.Add(doing);
            var w = shell.A.Work;
            w.Changed += Refresh;
            w.Over += delegate (HelperJob j, bool good, string line)
            {
                failed = good || line == "" ? null : line;
                if (good && line != "" && j.DoneKey != null) shell.Say(line);
                if (failed != null && shell.At == "play") shell.Say(failed);
                shell.A.Later(shell.RefreshAll);
            };
        }
        void Cross() { if (failed != null) { failed = null; Refresh(); } else shell.A.Work.Cancel(); }
        public void Refresh()
        {
            var w = shell.A.Work;
            bool show = shell.At != "play" && (w.Busy || failed != null);
            Visibility = show ? Visibility.Visible : Visibility.Collapsed;
            if (!show) return;
            name.Text = w.Title; doing.Text = failed ?? w.Doing;
            log.Words = T.Get("b.log");
            log.Visibility = failed != null && w.LogPath != null ? Visibility.Visible : Visibility.Collapsed;
            cross.Visibility = failed != null || w.CanStop ? Visibility.Visible : Visibility.Collapsed;
            double p = failed != null ? 0 : Math.Max(0, w.Part);
            fill.Width = ActualWidth * p;
        }
    }
}
