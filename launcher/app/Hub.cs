// Everything the launcher knows and can do, in one place, without a window: the pages (Page*.cs) and the tests use the same.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Reflection;
using System.Threading;
using System.Windows.Threading;

namespace Gt5Launcher
{
    class Hub
    {
        public const string Web = "https://github.com/MormonFTP-hub/gt5-recomp", Discord = "https://discord.gg/xvhGcuD7Kk";
        public static string Me { get { return Assembly.GetExecutingAssembly().Location; } }

        public readonly Paths P;
        public readonly Settings S;
        public readonly GpuInfo Gpu;
        public readonly bool Look;              // pictures and tests: nothing is written, fetched or started
        public bool Writes;                     // (the click test: settings.bat is written all the same)
        public readonly Care Care;
        public readonly Rows Rows;
        public readonly Game Game;
        public readonly Updater Up;
        public readonly JobRunner Work = new JobRunner();
        public readonly VersionWork Version;
        public readonly SaveWork Saves;
        public readonly Mods Mods;
        public readonly Cars Cars;
        public readonly Lan Lan;
        public readonly Party Party;
        public readonly Parts Parts;
        public readonly Reporter Report;
        public readonly MoveWork Move;
        public readonly Devices Devices = new Devices();
        public readonly ControlFiles Controls;
        public readonly HdRepair HdPack;
        public Shell Shell;
        public Action Close = delegate { }, Down = delegate { }, Front = delegate { };
        public Func<bool> IsSmall = delegate { return false; };
        readonly Dispatcher ui = Dispatcher.CurrentDispatcher;

        public Hub(Paths p, bool look)
        {
            P = p; Look = look;
            S = new Settings(P.Settings);
            Controls = new ControlFiles(P.Gt5, Devices) { May = delegate { return !Look || Writes; } };
            Gpu = GpuInfo.Read(); Gpu.LookForAddOn(P.Exe);
            Care = new Care(P, S, Gpu); Care.Start(look);
            T.Follow(S);
            Work.Logs = P.Logs; Work.Gt5 = P.Gt5;
            Game = new Game(this); Up = new Updater(this); Version = new VersionWork(this); Saves = new SaveWork(this); Mods = new Mods(this); Cars = new Cars(this);
            Lan = new Lan(this); Party = new Party(this); Parts = new Parts(this); Report = new Reporter(this); Move = new MoveWork(this); Rows = new Rows(this);
            HdPack = new HdRepair(P.Gt5, delegate { return Busy; }, Later, After, delegate (string l) { ProblemReport.Log(P, l); });
        }

        // What the start of the launcher sets right or looks up, once its window is there.
        public void Begin()
        {
            if (Look) return;
            Game.KeepOffBadProcessors();                                  // first: whatever is started from here keeps off them too
            Version.LeftOver();
            if (!Version.Unfinished("cut")) { if (SaveProfiles.Unfinished(P)) Saves.FinishSwitch(null); else Move.Old(true); }
            Game.LookBack();
            Party.Resume();
            Up.LookAside();
            if (S.Get("GT5_LAUNCHER_AUTOCHECK") == "1") Up.Check();        // off is written as nothing
            HdPack.Look();
        }

        public void Later(Action a) { ui.BeginInvoke(DispatcherPriority.Normal, a); }
        // One line at the bottom for a few seconds: why a press did nothing.
        public void Say(string line) { if (Shell != null) Shell.Say(line); }

        // -- settings.bat --
        public void Save() { if (Look && !Writes) return; try { S.Save(); } catch (Exception e) { ProblemReport.Log(P, "settings.bat couldn't be written: " + e.Message); Say(T.Get("e.settings")); } }
        // A slider on its way: written once it rests.
        DispatcherTimer rest;
        public void SaveSoon()
        {
            if (Look) { Save(); return; }
            if (rest == null) { rest = new DispatcherTimer(DispatcherPriority.Normal, ui) { Interval = TimeSpan.FromMilliseconds(300) }; rest.Tick += delegate { rest.Stop(); Save(); }; }
            rest.Stop(); rest.Start();
        }
        // A row was changed: written at once.
        public void Saved(string key)
        {
            if (key == "PS3_USER_NAME") Lan.Prepare();       // the name in a LAN room is made from it
            Save();
            if (key == "PS3_LANG" || key == "GT5_LAUNCHER_LANG") { string was = T.Lang; T.Follow(S); if (was != T.Lang) Later(delegate { if (Shell != null) Shell.Rebuild(); }); }
        }
        // The file changed meanwhile (the game's own menu, an editor): read again.
        public void Reload()
        {
            if (Look || !S.ChangedOnDisk()) return;
            if (!S.Reload()) return;
            Care.Values(false);
            string was = T.Lang; T.Follow(S);
            if (Shell == null) return;
            if (was != T.Lang) Shell.Rebuild(); else Shell.RefreshAll();
        }
        public bool TestBuilds
        {
            get { return S.Get("GT5_LAUNCHER_TEST") == "1" || (S.Get("GT5_LAUNCHER_TEST") == "" && Updater.IsTest(P.InstalledVersion())); }
            set { S.Set("GT5_LAUNCHER_TEST", value ? "1" : "0"); Save(); Up.Check(); }
        }

        // -- helpers --
        // A script changes the install, or an update does.
        public bool Busy { get { return Work.Busy || Up.Busy || Saves.Busy; } }
        public void Run(HelperJob j) { Run(j, 0); }
        void Run(HelperJob j, int tries)
        {
            if (Look) return;
            // The one before is just ending (it calls for the next itself): a moment later.
            if (Busy) { if (tries >= 40 || Up.Busy) { Say(T.Get("e.busy")); return; } After(300, delegate { Run(j, tries + 1); }); return; }
            Work.Run(j);
        }
        public void After(int ms, Action a)
        {
            var t = new DispatcherTimer(DispatcherPriority.Normal, ui) { Interval = TimeSpan.FromMilliseconds(ms) };
            t.Tick += delegate { t.Stop(); a(); };
            t.Start();
        }
        // The game's files can be changed now; else one line says why not.
        public bool Free()
        {
            if (Busy) { Say(T.Get("e.busy")); return false; }
            if (Game.Up) { Say(T.Get("fail.game")); return false; }
            Cars.Pass.Stop();                                        // (it reads what is about to change; it starts again when it is needed)
            HdPack.Stop();
            return true;
        }
        public string Script(string name) { return Path.Combine(P.Gt5, "scripts", name); }

        public static void Open(string what)
        {
            Outside.Open(what);
        }
        public void OpenFolder(string dir)
        {
            if (!Outside.Folder(dir)) Say(T.Get("e.start"));
        }
        public void ShowPlay() { if (Shell != null) Shell.Go("play"); }
        // A row that opens something of its own.
        public void OpenPart(string id) { OpenParts.Open(this, id); }
    }
}
