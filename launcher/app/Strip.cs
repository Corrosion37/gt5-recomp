// The bottom of every page: PLAY, always at the same place at the right, and beside it what is going on. On the Play page the left side is
// the page's own (its version, an update); everywhere else it says what is being worked on, or what stands in the game's way.
using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;

namespace Gt5Launcher
{
    class Foot : Grid
    {
        // PLAY's place, from the right and the bottom edge; High: what the pages leave free for it.
        public const double Right = 44, Low = 15, Tall = 54, High = 84;
        readonly Shell shell; readonly Border back;
        public const double Wide1 = 300, Tall1 = 76, Low1 = 26;            // PLAY on its own page
        public bool Clear { set { Height = value ? Tall1 + Low1 + 8 : High; back.Visibility = value ? Visibility.Collapsed : Visibility.Visible; Play.Width = value ? Wide1 : 250; Play.Height = value ? Tall1 : Tall; Play.Margin = new Thickness(0, 0, Right, value ? Low1 : Low); Play.Large = value; } }      // the Play page's picture shows through
        public readonly PlayBtn Play;
        public readonly Strip Strip;
        Hub A { get { return shell.A; } }
        public Foot(Shell s)
        {
            shell = s; Height = High; VerticalAlignment = VerticalAlignment.Bottom;
            Play = new PlayBtn { Height = Tall, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(0, 0, Right, Low) };
            Strip = new Strip(s) { VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(44, 0, Right + Play.Width + 24, Low) };
            back = new Border { Background = Ui.Foot, BorderBrush = Ui.Line, BorderThickness = new Thickness(0, 1, 0, 0) };
            Children.Add(back); Children.Add(Strip); Children.Add(Play);
            Play.Click += Press;
            A.Game.Changed += Refresh; A.Up.Changed += Refresh; A.Work.Changed += Refresh;
        }
        void Press()
        {
            if (A.Busy) { if (!A.Work.Busy) A.Say(T.Get("e.busy")); return; }
            var t = A.Game.State == GameState.Idle ? A.Game.Stopper() : null;
            if (t != null && t.Do != null) t.Do(); else A.Game.Play();
        }
        public void Refresh()
        {
            var t = A.Game.Now();
            bool stops = t != null && t.Stops, updates = A.Up.Busy || PagePlay.Updates >= 0;
            if (A.Work.Busy) Play.Show("", A.Work.Part, true);
            else if (A.Game.State == GameState.Preparing) Play.Show("", A.Game.Part, true);
            else if (A.Game.State == GameState.Running) Play.Show(T.Get("play.runs"), -1, false);
            else Play.Show(stops && t.Button != null ? t.Button.ToUpper() : T.Get("play"), -1, false);
            Play.Dead = stops && t.Do == null || updates;
            Strip.Refresh(stops ? t.Text : updates ? PagePlay.UpdateNow(A) : "");
            if (A.Game.State == GameState.Running) A.Work.Ready = "";
        }
    }

    // What is being done and how it stands, a cross to stop it. It goes when the work is done; when it failed it stays with one sentence
    // until it is closed, and so does the word for something long that was finished.
    class Strip : Grid
    {
        readonly Shell shell;
        readonly TextBlock name, doing;
        readonly IconBtn cross;
        readonly Btn log;
        string failed;                       // the sentence, while it stands
        public Strip(Shell s)
        {
            shell = s; Height = Foot.Tall; Visibility = Visibility.Collapsed;
            var d = new StackPanel { Orientation = Orientation.Horizontal }; Children.Add(d);
            name = Ui.Bold("", 14, Ui.Text); name.Margin = new Thickness(0, 0, 14, 0); d.Children.Add(name);
            doing = Ui.Label("", 14, Ui.Dim); d.Children.Add(doing);
            log = new Btn(T.Get("b.log"), Look2.Plain, delegate { if (shell.A.Work.LogPath != null) Hub.Open(shell.A.Work.LogPath); }) { Margin = new Thickness(16, 0, 0, 0) }; d.Children.Add(log);
            cross = new IconBtn(Ui.Cross, T.Get("b.cancel"), 40, Cross) { Margin = new Thickness(8, 0, 0, 0) }; d.Children.Add(cross);
            shell.A.Work.Over += delegate (HelperJob j, bool good, string line)
            {
                failed = good || line == "" ? null : line;
                if (good && line != "" && j.DoneKey != null) shell.Say(line);
                if (failed != null && shell.At == "play") shell.Say(failed);
                shell.A.Later(shell.RefreshAll);
            };
        }
        void Cross() { if (failed != null) { failed = null; shell.Foot.Refresh(); } else if (shell.A.Work.Ready != "") shell.A.Work.Ready = ""; else shell.A.Work.Cancel(); }
        // other: what the foot has to say when nothing is being done here.
        public void Refresh(string other)
        {
            var w = shell.A.Work;
            if (w.Busy) failed = null;           // the next work: what became of the one before is past
            bool work = w.Busy || failed != null, ready = !work && other == "" && w.Ready != "", show = shell.At != "play" && (work || ready || other != "");
            Visibility = show ? Visibility.Visible : Visibility.Collapsed;
            if (!show) return;
            name.Text = work ? w.Title : ""; name.Visibility = work ? Visibility.Visible : Visibility.Collapsed;
            doing.Text = failed ?? (work ? w.Doing : ready ? w.Ready : other); doing.Foreground = work ? Ui.Dim : Ui.Text;
            log.Words = T.Get("b.log");
            log.Visibility = failed != null && w.LogPath != null ? Visibility.Visible : Visibility.Collapsed;
            cross.Visibility = ready || work && (failed != null || w.CanStop) ? Visibility.Visible : Visibility.Collapsed;
            // Long words end in dots before PLAY; what can be pressed stays.
            double left = ActualWidth - 8; foreach (FrameworkElement e in new FrameworkElement[] { name, log, cross }) { if (e.Visibility != Visibility.Visible) continue; e.Measure(new Size(2000, 100)); left -= e.DesiredSize.Width; }
            doing.MaxWidth = Math.Max(60, left);
        }
        protected override void OnRenderSizeChanged(SizeChangedInfo i) { base.OnRenderSizeChanged(i); if (i.WidthChanged && shell.Foot != null) shell.Foot.Refresh(); }
    }

    // The big button. While something is being prepared it is its own progress: the red runs through it from the left.
    class PlayBtn : Stop
    {
        readonly TextBlock text;
        readonly Border fill;
        readonly Grid g;
        double part = -1; bool works, dead, large;
        public bool Large { set { large = value; if (text.Text != "") Show(Say, part, works); } }
        public PlayBtn()
        {
            Width = 250; Height = 54; CornerRadius = new CornerRadius(8); Cursor = Cursors.Hand; BorderThickness = new Thickness(2); ClipToBounds = true;
            text = Ui.Big("", 27, Ui.Text); text.HorizontalAlignment = HorizontalAlignment.Center;
            fill = new Border { Background = Ui.Red, HorizontalAlignment = HorizontalAlignment.Left, Width = 0, CornerRadius = new CornerRadius(6) };
            g = new Grid(); g.Children.Add(fill); g.Children.Add(text); Child = g;
            Look();
        }
        public bool Dead { set { dead = value; Look(); } }
        public void Show(string word, double p, bool working)
        {
            part = p; works = working;
            text.Text = !working ? word : p >= 0 ? Math.Floor(p * 100) + " %" : T.Get("play.prep");
            text.FontSize = (text.Text.Length > 14 ? 19 : 27) * (large ? 1.3 : 1);
            Say = text.Text;
            Look();
        }
        protected override void Look()
        {
            base.Look();
            if (fill == null) return;
            bool hot = (over || mark) && !dead;
            Background = works || dead ? Ui.Off : hot ? Ui.RedHot : Ui.Red;
            text.Opacity = dead ? 0.5 : 1;
            fill.Visibility = works ? Visibility.Visible : Visibility.Collapsed;
            fill.Width = Math.Max(0, Math.Min(1, part)) * (Width - 4);
        }
    }
}
