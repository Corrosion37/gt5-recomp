// GT5 Course Maker: every text the program shows, in one table, keyed for translation.
//
// Other languages: coursemaker\lang\<code>.txt (es, pt-br, fr, it, de, ru, zh), built into the exe, one "key<TAB>text"
// per line, \n for a new line inside a text. Keys a file leaves out stay in English. The language is the launcher's
// (GT5_LAUNCHER_LANG in GT5\settings.bat), else Windows' display language; GT5_COURSEMAKER_LANG overrides both.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;

namespace Gt5CourseMaker
{
    static class S
    {
        static readonly Dictionary<string, string> En = new Dictionary<string, string>
        {
            { "app.name", "GT5 Course Maker" },
            { "app.untitled", "New track" },
            { "btn.ok", "OK" },
            { "btn.cancel", "Cancel" },
            { "btn.close", "Close" },
            { "btn.save", "Save" },
            { "btn.delete", "Delete" },
            { "unit.km", "km" },
            { "unit.m", "m" },
            { "unit.kmh", "km/h" },

            // the first screen
            { "start.title", "Course Maker" },
            { "way.draw", "Draw it" },
            { "way.draw.sub", "One line becomes a road" },
            { "way.picture", "From a picture" },
            { "way.picture.sub", "A map, a photo, a sketch" },
            { "way.real", "Real circuit" },
            { "way.real.sub", "Known circuits, ready to change" },
            { "way.random", "Random" },
            { "way.random.sub", "A new track with every roll" },
            { "start.mine", "My tracks" },
            { "start.none", "Tracks you make appear here." },
            { "start.open", "Open a file" },
            { "start.game", "In the game" },
            { "bin.title", "Delete track" },
            { "bin.text", "Delete \"{0}\"? This can't be undone." },
            { "dice.again", "Roll again" },
            { "dice.take", "Use this track" },
            { "dice.curvy", "Corners" },
            { "rc.credit", "Map data © OpenStreetMap contributors (Open Database License)." },
            { "rc.err.file", "Can't read this circuit file." },

            // from a picture
            { "pic.title", "Pick a picture of a track" },
            { "pic.looking", "Looking for the track..." },
            { "pic.found", "Not the right line? Click the road." },
            { "pic.none", "No track found. Click the road." },
            { "pic.notthere", "No road there. Click right on it." },
            { "pic.over", "Draw over it" },
            { "pic.other", "Other picture" },
            { "pic.bad", "This picture can't be read." },

            // the editor
            { "ed.back", "All tracks" },
            { "ed.name", "Track name" },
            { "ed.undo", "Undo" },
            { "ed.redo", "Redo" },
            { "ed.map", "Map" },
            { "ed.both", "Map and 3D" },
            { "ed.3d", "3D" },
            { "ed.more", "More" },
            { "ed.save", "Save to game" },
            { "ed.live", "Show in game" },
            { "ed.fit", "Show all" },
            { "ed.ride", "Ride along" },
            { "ed.pause", "Pause" },
            { "ed.stop", "Stop" },
            { "ed.hour", "Time of day" },
            { "ed.corner1", "{0} corner" },
            { "ed.corners", "{0} corners" },
            { "ed.up", "{0} m of hills" },
            { "view.name", "3D view" },
            { "view.none", "3D isn't available on this PC." },
            { "map.name", "Map" },
            { "map.empty", "Draw your track" },
            { "map.empty2", "Hold the mouse button and draw a line." },
            { "strip.name", "Hills" },
            { "tool.draw", "Draw" },
            { "tool.shape", "Shape" },
            { "tool.width", "Width" },
            { "tool.hills", "Hills" },
            { "tool.pieces", "Pieces" },
            { "tool.draw.tip", "Draw a road, or a stretch of it" },
            { "tool.shape.tip", "Pull the road and its corners" },
            { "tool.width.tip", "Pull the edge of the road" },
            { "tool.hills.tip", "Pull the road up or down" },
            { "tool.pieces.tip", "Put a ready piece on the road" },
            { "card.loop", "Loop" },
            { "card.oneway", "One way" },
            { "card.corner", "Corner {0}" },
            { "card.remove", "Remove corner" },
            { "card.bend", "Slight bend" },
            { "card.tight", "Tight" },
            { "card.wide", "Wide" },
            { "card.lean", "Banking" },
            { "card.length", "Length" },
            { "card.turn", "Turn around" },
            { "card.allwidth", "Width" },
            { "card.allhills", "Hills" },
            { "card.flat", "Flat" },
            { "card.steep", "Steep" },
            { "card.here", "Drive here" },
            { "piece.hairpin", "Hairpin" },
            { "piece.chicane", "Chicane" },
            { "piece.esses", "Esses" },
            { "piece.banked", "Banked curve" },
            { "piece.straight", "Straight" },
            { "piece.crest", "Crest" },
            { "piece.dip", "Dip" },
            { "pl.title", "Place" },
            { "ed.laid", "The road now lies on the land." },
            { "ed.moved", "Now in {0}. {1} can't be edited yet." },
            { "theme.toscana", "Toscana" },
            { "theme.eifel", "Eifel" },
            { "theme.aso", "Mount Aso" },
            { "theme.alaska", "Alaska" },
            { "theme.liege", "Liège" },
            { "theme.eifel_kart", "Eifel kart track" },
            { "theme.tokyo_kart", "Tokyo Bay kart track" },
            { "wx.1", "Sunny" },
            { "wx.2", "Wet" },
            { "wx.3", "Snow" },
            { "say.small", "Draw a longer line." },
            { "say.noroom", "No room for that here." },
            { "say.few", "A track needs three corners." },
            { "say.newroad", "New road." },

            // the running game
            { "live.stop", "Stop showing" },
            { "live.sending", "Sending the track" },
            { "live.starting", "Starting the game" },
            { "live.waiting", "Waiting for the game" },
            { "live.building", "The game is building it" },
            { "live.there", "In the game" },
            { "live.scenery", "Race on one of your tracks in {0}" },
            { "live.first", "Save it to the game, then race on it" },
            { "live.replay", "Waiting for the replay to end" },
            { "live.paused", "Waiting for the race to go on" },
            { "live.online", "Not while playing online" },
            { "live.split", "Not in split screen" },
            { "live.release", "Only with game 1.00 (Europe, Asia)" },
            { "live.failed", "The game couldn't build it" },
            { "live.ended", "The game is closed." },
            { "live.nogame", "Game not found." },
            { "live.nostart", "The game didn't start." },

            // files
            { "mo.new", "New track" },
            { "mo.open", "Open a file" },
            { "mo.saveas", "Save as a file" },
            { "mo.share", "Share as a ZIP" },
            { "mo.picture", "Save a picture" },
            { "mo.author", "Your name" },
            { "mo.keys", "Keys" },
            { "dlg.open", "Open a track" },
            { "dlg.filter", "Course Maker tracks (*.gt5track)|*.gt5track" },
            { "dlg.openfilter", "Tracks and pictures|*.gt5track;*.pwy;*.zip;*.png;*.jpg;*.jpeg;*.bmp" },
            { "dlg.pictures", "Pictures|*.png;*.jpg;*.jpeg;*.bmp;*.gif" },
            { "dlg.zip", "Shared track (*.zip)|*.zip" },
            { "dlg.png", "PNG picture (*.png)|*.png" },
            { "st.saved", "Saved {0}." },
            { "st.kept", "Saved. Every change is kept." },
            { "err.open", "Couldn't open {0}.\n\n{1}" },
            { "err.save", "Couldn't save {0}.\n\n{1}" },
            { "err.general", "That didn't work:\n\n{0}\n\nYour track is still open." },
            { "err.notproject", "This isn't a track, or it's damaged." },
            { "err.denied", "Windows blocked it. The folder is protected." },
            { "err.notpwy", "This isn't a GT5 track file, or it's damaged." },
            { "err.pwykey", "Unknown game version." },
            { "err.notzip", "There's no track in this ZIP." },
            { "err.helperslow", "It took too long and was stopped." },
            { "err.savebusy", "Another window is changing this save. Try again." },
            { "err.rules", "The game can't build this road: {0}" },
            { "rule.rows", "too few rows" },
            { "rule.line", "row {0} isn't straight across" },
            { "rule.square", "row {0} isn't square to the road" },
            { "rule.loop", "the loop isn't closed" },
            { "rule.segments", "its parts don't cover every row" },
            { "rule.length", "{0} m stated, {1} m long" },
            { "rule.start", "start or finish off the road" },
            { "rule.zones", "zones out of order" },
            { "rule.bounds", "sections out of order" },
            { "rule.p2p", "start or finish too close to an end" },

            // saving into the game
            { "region.eu", "Europe" },
            { "region.us", "North America" },
            { "region.asia", "Asia" },
            { "region.jp", "Japan" },
            { "region.other", "Game" },
            { "og.nogame", "Game not found." },
            { "og.nosave.long", "No saved data yet. Play the game once first." },
            { "sg.title", "Save to game" },
            { "sg.where", "Where to" },
            { "sg.new", "New track" },
            { "sg.saving", "Saving..." },
            { "sg.running", "Close the game first." },
            { "sg.done2", "\"{0}\" is in the game." },
            { "sg.backup2", "A copy of the old track is kept." },
            { "sg.nohelper", "Update GT5 first, or replace a track." },
            { "sg.nohelper.short", "Update GT5 first, or replace a track." },
            { "sg.notlisted", "Saved, but not in the game's list. Save it as a new track." },
            { "sg.oldname", "Saved. The game's list still shows the old name." },
            { "sg.full", "The game's list is full. Replace a track." },
            { "sg.first", "Start the game once with this save first." },
            { "sg.failed", "It couldn't be saved. Nothing was changed." },
            { "sg.half", "Only half of it was saved. Save it again." },
            { "about.text", "Fan-made. Not connected with Sony Interactive Entertainment or Polyphony Digital." },
            { "keys.board", "Keyboard" },
            { "keys.pad", "Controller" },
            { "pad.list", "Left stick|Move\nRight stick|Look around\nLT / RT|Further away, closer\nLB / RB|Back or on along the road\nD-pad|Change it there, or pick a button\nA|Press, or put the piece there\nB|Back\nX|Undo\nRight stick, pressed|Redo\nY|Ride along\nView|Map, both, 3D\nMenu|Show in game" },
            { "keys.list", "1 - 5|Tools\nR|Ride along\nCtrl+Z / Ctrl+Y|Undo, redo\nDelete|Remove the corner\n, / .|Back or on along the road\nArrows|Change it there, or move the view\nEnter|Put the piece there\nMouse wheel|Closer, further away\nRight button|Move the map or the camera\nDouble-click in 3D|Go there\nCtrl+0|Show all\nCtrl+G|Save to game\nCtrl+L|Show in game\nCtrl+N / Ctrl+O|New, open\nCtrl+V|A copied picture as a track\nF11|Full screen" },
        };

        static Dictionary<string, string> local;

        public static string Get(string key)
        {
            string s;
            if (local != null && local.TryGetValue(key, out s)) return s;
            return En.TryGetValue(key, out s) ? s : key;
        }

        public static string Lang = "en";
        // What a language file lacks or has wrong, for the self test.
        internal static string Faults(string code)
        {
            var t = new Dictionary<string, string>(); using (var s = typeof(S).Assembly.GetManifestResourceStream("cm." + code + ".txt")) { if (s == null) return "no file"; using (var r = new StreamReader(s, Encoding.UTF8)) for (string l; (l = r.ReadLine()) != null; ) { int i = l.IndexOf('\t'); if (i > 0 && l[0] != '#') t[l.Substring(0, i)] = l.Substring(i + 1).Replace("\\n", "\n"); } }
            string bad = ""; foreach (var kv in En) { string v; if (!t.TryGetValue(kv.Key, out v)) { bad += " " + kv.Key; continue; } foreach (string m in new[] { "{0}", "{1}", "|", "\n" }) if (v.Split(new[] { m }, StringSplitOptions.None).Length != kv.Value.Split(new[] { m }, StringSplitOptions.None).Length) { bad += " " + kv.Key + "!"; break; } } foreach (string k in t.Keys) if (!En.ContainsKey(k)) bad += " -" + k; return bad;
        }

        // The launcher's language, as the launcher picks it: its own setting, the game's (PS3_LANG), else Windows'; GT5_COURSEMAKER_LANG first.
        public static void LoadLanguage(string gt5Dir)
        {
            local = null; Lang = "en";
            try
            {
                string code = Environment.GetEnvironmentVariable("GT5_COURSEMAKER_LANG");
                if (string.IsNullOrEmpty(code) && gt5Dir != null)
                {
                    string bat = Path.Combine(gt5Dir, "settings.bat");
                    if (File.Exists(bat))
                    {
                        string[] lines = File.ReadAllLines(bat);
                        code = Setting(lines, "GT5_LAUNCHER_LANG");
                        if (code == "") code = Setting(lines, "PS3_LANG");
                    }
                }
                if (string.IsNullOrEmpty(code))
                {
                    code = CultureInfo.CurrentUICulture.TwoLetterISOLanguageName;
                }
                code = code.Trim().ToLowerInvariant();
                if (code.StartsWith("zh")) code = "zh";      // the game has two, zh-t and zh-s
                if (code.StartsWith("pt")) code = "pt-br";
                if (code == "" || code == "en" || code == "en-gb") return;
                using (var st = typeof(S).Assembly.GetManifestResourceStream("cm." + code + ".txt"))
                {
                    if (st == null) return;
                    var d = new Dictionary<string, string>();
                    using (var r = new StreamReader(st, new UTF8Encoding(false)))
                    {
                        string line;
                        while ((line = r.ReadLine()) != null)
                        {
                            int t = line.IndexOf('\t');
                            if (t <= 0 || line.StartsWith("#")) continue;
                            string v = Unesc(line.Substring(t + 1));
                            if (v.Trim() != "") d[line.Substring(0, t).Trim()] = v;
                        }
                    }
                    local = d; Lang = code;
                }
            }
            catch { local = null; Lang = "en"; }
        }

        // A setting in settings.bat's lines: the last one, "" when it isn't there.
        static string Setting(string[] lines, string key)
        {
            string v = "";
            foreach (var line in lines)
            {
                var m = System.Text.RegularExpressions.Regex.Match(line, "^\\s*@?set\\s+(?:\"" + key + "=([^\"]*)\"|" + key + "=(.*))$",
                                                                   System.Text.RegularExpressions.RegexOptions.IgnoreCase);
                if (m.Success) v = (m.Groups[1].Success ? m.Groups[1].Value : m.Groups[2].Value).Trim();
            }
            return v;
        }

        static string Unesc(string s)
        {
            var sb = new StringBuilder();
            for (int i = 0; i < s.Length; i++)
            {
                if (s[i] == '\\' && i + 1 < s.Length)
                {
                    char c = s[++i];
                    sb.Append(c == 'n' ? '\n' : c == 't' ? '\t' : c);
                }
                else sb.Append(s[i]);
            }
            return sb.ToString();
        }
    }
}
