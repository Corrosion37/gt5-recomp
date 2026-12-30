// Save sync: the same save on several PCs, through a folder they share. GT5\scripts\save_sync.py does all the work and keeps the backups; here
// are its window, what happens before Play and after the game, and the question when two PCs went on from the same save.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    static class SaveSync
    {
        const string Py = "save_sync.py";
        static Shell S; static Border place;                         // the window, while it is open
        public static bool On(Paths p) { try { return File.Exists(Path.Combine(p.Gt5, "save_sync", "sync.json")); } catch { return false; } }

        // -- the window --
        public static void Open(Shell s)
        {
            S = s; place = new Border { MinHeight = 200 };
            s.Sheet2(T.Get("sy"), new Scroll(place), 720, -470, delegate { place = null; });
            Read(s.A);
        }
        static void Read(Hub A) { if (place != null) A.Saves.Ask(Py, new[] { "status" }, delegate (Answer a) { if (a.Ok) Stand(a.R); else if (a.Why != "look") A.Say(Line(a)); }); }
        static Btn B(string key, Action a) { return new Btn(T.Get(key), Look2.Plain, a); }

        public static void Stand(Dictionary<string, object> r)
        {
            if (place == null) return;
            var A = S.A; var l = new RowList();
            string folder = ModTools.Str(r, "folder");
            if (ModTools.Str(r, "state") != "on")
            {
                foreach (var p in ModTools.Rows(r, "places")) { string f = ModTools.Str(p, "folder"); l.Add(ModTools.Str(p, "name"), f, new Buttons(B("b.use", delegate { Use(A, f); }))); }
                l.Add(T.Get("sy.other"), T.Get("sy.other.u"), new Buttons(B("hd.folder", delegate { Choose(A); })));
            }
            else
            {
                l.Add(T.Get("sy.folder"), ModTools.True(r, "there") ? folder : T.Get("sy.away"), new Buttons(B("b.folder", delegate { Files2.Show(Path.Combine(folder, "GT5 Save Sync")); }), B("b.change", delegate { Choose(A); })));
                l.Add(T.Get("sy.last"), ModTools.True(r, "paused") ? T.Get("sy.paused") : PageMods.Under(When(r, "at"), When(r, "at") == "" ? T.Get("sy.never") : ModTools.Str(r, "by")), new Buttons(B("sy.now", delegate { Now(A); })));
                var sw = new Switch(ModTools.True(r, "settings"));
                sw.Changed += delegate (bool on) { A.Saves.Change(Py, new[] { "settings", on ? "on" : "off" }, delegate { A.Reload(); Read(A); }, delegate { Read(A); }); };
                l.Add(T.Get("sy.settings"), T.Get("sy.settings.u"), sw);
                l.Add(T.Get("sy"), null, new Buttons(B("sy.off", delegate { A.Saves.Change(Py, new[] { "off" }, delegate (Answer a) { Stand(a.R); }, null); })));
            }
            var stops = new List<Stop>(); if (place.Child != null) Ui.Stops(place, stops);
            int row = Math.Max(0, stops.IndexOf(S.Current)); bool keys = S.ByKeys;        // the keys stay on their row
            place.Child = l; S.Settle();
            stops.Clear(); Ui.Stops(l, stops);
            if (S.Layers <= 1 && stops.Count > 0) S.Put(stops[Math.Min(row, stops.Count - 1)], keys);
        }
        static string When(Dictionary<string, object> r, string k)
        {
            double s; if (!double.TryParse(ModTools.Str(r, k), NumberStyles.Float, CultureInfo.InvariantCulture, out s) || s <= 0) return "";
            try { return new DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind.Utc).AddSeconds(s).ToLocalTime().ToString("g", CultureInfo.CurrentCulture); } catch { return ""; }
        }
        static void Choose(Hub A) { string f = Files2.Folder(""); if (!string.IsNullOrEmpty(f)) Use(A, f); }
        static void Use(Hub A, string folder) { A.Saves.Change(Py, new[] { "on", folder }, delegate (Answer a) { Stand(a.R); A.Later(delegate { Now(A); }); }, null); }
        static void Now(Hub A) { A.Saves.Change(Py, new[] { "sync" }, delegate (Answer a) { Done(A, a, null); }, null, delegate (Answer a) { return Wrong(A, a, null); }); }

        // -- before Play --
        static DateTime good = DateTime.MinValue; static bool at;    // when it was last done for a Play: the shaders may still have to be prepared after it
        // True: it is at work, and goes on with then itself.
        public static bool First(Hub A, Action then)
        {
            if (at) return true;
            if (!On(A.P) || (DateTime.UtcNow - good).Duration() < TimeSpan.FromMinutes(15)) return false;
            at = true; A.Say(T.Get("sy.at"));
            Action go = delegate { good = DateTime.UtcNow; then(); };
            A.Saves.Change(Py, new[] { "sync", "--before" }, delegate (Answer a) { at = false; Done(A, a, go); }, delegate { at = false; }, delegate (Answer a) { at = false; return Wrong(A, a, go); });
            return true;
        }
        public static void Started() { good = DateTime.MinValue; }
        // -- after the game. The helper that play.bat started does it too, for when the launcher is closed: whichever is second finds nothing to do. --
        public static void After(Hub A) { if (On(A.P)) Now(A); }

        // What the script did. then: the game, that waits for it; null: none does.
        static void Done(Hub A, Answer a, Action then)
        {
            string st = ModTools.Str(a.R, "state"), pc = ModTools.Str(a.R, "pc"); Read(A);
            if (st == "in") A.Reload();                               // settings may have come along
            if (st == "ask") { Which(A, ModTools.Rows(a.R, "choices"), then); return; }
            string line = st == "in" ? string.Format(T.Get("sy.in"), pc) : st == "away" ? T.Get("sy.away") : st == "version" ? string.Format(T.Get("sy.version"), pc) : then == null && (st == "same" || st == "out") ? T.Get("sy.same") : null;
            if (then != null && (st == "late" || st == "open" || st == "version"))
            {
                string q = st == "version" ? line : pc == "" ? T.Get("sy.late1") : string.Format(T.Get("sy." + st), pc);
                A.Shell.Ask(q, null, T.Get("sy.anyway"), T.Get("b.cancel"), then, null);
                return;
            }
            if (line != null) A.Say(line);
            if (then != null) then();
        }
        // It couldn't: the game starts all the same, with the save that is here, unless that save isn't whole yet.
        static bool Wrong(Hub A, Answer a, Action then)
        {
            if (a.Why == "look") return false;
            A.Say(Line(a)); Read(A);
            if (then != null && a.Why != "half" && a.Why != "busy" && a.Why != "game") then();
            return true;
        }
        static string Line(Answer a) { return T.Has("sy.f." + a.Why) ? T.Get("sy.f." + a.Why) : SaveWork.Line(a); }

        // -- two PCs went on from the same save --
        static Layer asked;
        public static void Which(Hub A, List<Dictionary<string, object>> saves, Action then)
        {
            if (asked != null) return;
            var p = new RowList();
            var t = Ui.Label(T.Get("sy.which.text"), 14, Ui.Dim); t.Margin = new Thickness(0, 0, 0, 12); p.Children.Add(t);
            foreach (var x in saves)
            {
                string id = ModTools.Str(x, "id"), name = ModTools.Str(x, "name"); if (ModTools.True(x, "here")) name = string.Format(T.Get("sy.here"), name);
                var w = new List<string>(); double cr;
                if (ModTools.True(x, "late")) w.Add(T.Get("sy.coming"));
                if (When(x, "played") != "") w.Add(When(x, "played"));
                if (ModTools.Str(x, "aspec_level") != "") w.Add("A-Spec " + ModTools.Str(x, "aspec_level")); if (ModTools.Str(x, "bspec_level") != "") w.Add("B-Spec " + ModTools.Str(x, "bspec_level"));
                if (double.TryParse(ModTools.Str(x, "credits"), NumberStyles.Float, CultureInfo.InvariantCulture, out cr)) w.Add("Cr. " + cr.ToString("N0", CultureInfo.CurrentCulture));
                p.Add(name, string.Join("  ·  ", w.ToArray()), new Buttons(B("b.use", delegate
                {
                    var l = asked; asked = null; A.Shell.Close(l);
                    A.Saves.Change(Py, new[] { "take", id }, delegate (Answer a) { Done(A, a, then); }, null, delegate (Answer a) { return Wrong(A, a, null); });
                })));
            }
            asked = A.Shell.Sheet2(T.Get("sy.which"), p, 720, -460, delegate { asked = null; });
        }

        // For the pictures.
        public static void Show(Shell s, Action<string> shot)
        {
            Func<string, Dictionary<string, object>> d = ModTools.Json;
            Open(s); Stand(d("{\"state\":\"off\",\"places\":[{\"name\":\"OneDrive\",\"folder\":\"C:\\\\Users\\\\Marta\\\\OneDrive\"},{\"name\":\"Dropbox\",\"folder\":\"C:\\\\Users\\\\Marta\\\\Dropbox\"}]}")); shot("savesync_off");
            Stand(d("{\"state\":\"on\",\"folder\":\"C:\\\\Users\\\\Marta\\\\OneDrive\",\"there\":true,\"settings\":true,\"at\":1798394400,\"by\":\"STEAMDECK\"}")); shot("savesync");
            Stand(d("{\"state\":\"on\",\"folder\":\"N:\\\\\",\"there\":false,\"paused\":true}")); shot("savesync_away"); s.CloseAll();
            Which(s.A, ModTools.Rows(d("{\"c\":[{\"id\":\"mine\",\"here\":true,\"name\":\"DESKTOP\",\"played\":1798390000,\"aspec_level\":21,\"bspec_level\":14,\"credits\":7345200},{\"id\":\"x\",\"name\":\"STEAMDECK\",\"played\":1798394400,\"aspec_level\":22,\"bspec_level\":14,\"credits\":6120000,\"late\":true}]}"), "c"), null);
            shot("savesync_which"); s.CloseAll();
            foreach (string q in new[] { "late", "open", "version" }) { Done(s.A, new Answer { Ok = true, R = d("{\"state\":\"" + q + "\",\"pc\":\"STEAMDECK\"}") }, delegate { }); shot("savesync_" + q); s.CloseAll(); }
        }
    }
}
