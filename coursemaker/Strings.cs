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
            { "app.untitled", "Untitled track" },
            { "btn.ok", "OK" }, { "btn.cancel", "Cancel" }, { "btn.close", "Close" },
            { "btn.save", "Save" }, { "btn.dontsave", "Don't save" },
            { "ask.save", "Save the changes to \"{0}\" first?" },

            // Menus
            { "m.file", "&File" }, { "m.edit", "&Edit" }, { "m.view", "&View" }, { "m.help", "&Help" },
            { "m.new", "&New track" }, { "m.open", "&Open..." }, { "m.recent", "Open &recent" },
            { "m.recent.none", "(no tracks yet)" }, { "m.recent.clear", "Clear the list" },
            { "m.save", "&Save" }, { "m.saveas", "Save &as..." },
            { "m.opengame", "Open from &game..." }, { "m.savegame", "Save to g&ame..." },
            { "m.export", "&Export" }, { "m.exportzip", "A track to share (ZIP)..." }, { "m.exportpic", "Picture of the map (PNG)..." }, { "m.exportthumbs", "The game's track pictures (PNG)..." },
            { "m.exit", "E&xit" },
            { "m.undo", "&Undo" }, { "m.redo", "&Redo" }, { "m.undo.what", "&Undo {0}" }, { "m.redo.what", "&Redo {0}" },
            { "m.addsec", "&Add a section" }, { "m.dupsec", "&Duplicate the section" }, { "m.removesec", "Re&move the section" },
            { "m.upsec", "Move the section &up" }, { "m.downsec", "Move the section do&wn" },
            { "m.seed", "New &seed" },
            { "m.makeroad", "Make the road &editable" }, { "m.droproad", "Back to the &preview" },
            { "m.pull", "Road tool: &Pull" }, { "m.smooth", "Road tool: Smoo&th" },
            { "key.del", "Del" },
            { "m.zoomin", "Zoom &in" }, { "m.zoomout", "Zoom &out" }, { "m.fit", "&Fit the track" },
            { "m.grid", "&Grid" }, { "m.corners", "&Corner numbers" }, { "m.seclabels", "&Section labels" },
            { "m.arrows", "&Direction arrows" }, { "m.checks", "C&hecks on the map" }, { "m.profile", "&Elevation profile" },
            { "m.helpitem", "&How it works" }, { "m.about", "&About GT5 Course Maker" },

            // Toolbar
            { "tb.new", "New" }, { "tb.new.tip", "New track (Ctrl+N)" },
            { "tb.open", "Open" }, { "tb.open.tip", "Open a track (Ctrl+O)" },
            { "tb.save", "Save" }, { "tb.save.tip", "Save (Ctrl+S)" },
            { "tb.undo", "Undo" }, { "tb.undo.tip", "Undo (Ctrl+Z)" },
            { "tb.redo", "Redo" }, { "tb.redo.tip", "Redo (Ctrl+Y)" },
            { "tb.add", "Add" }, { "tb.add.tip", "Add a section after the selected one (Insert)" },
            { "tb.seed", "New seed" }, { "tb.seed.tip", "New seed (Ctrl+R)" },
            { "tb.zoomin.tip", "Zoom in (Ctrl++)" }, { "tb.zoomout.tip", "Zoom out (Ctrl+-)" },
            { "tb.fit", "Fit" }, { "tb.fit.tip", "Whole track (Ctrl+0)" },
            { "tb.opengame", "Open from game" }, { "tb.opengame.tip", "Open a track saved in the game (Ctrl+Shift+O)" },
            { "tb.savegame", "Save to game" }, { "tb.savegame.tip", "Save into the game (Ctrl+Shift+G)" },

            // Status bar
            { "st.ready", "Ready." }, { "st.new", "New track." },
            { "st.opened", "Opened {0}." }, { "st.saved", "Saved {0}." }, { "st.exported", "Saved the picture {0}." },
            { "st.thumbs", "Saved the track pictures." },
            { "st.openedgame", "Opened {0} from the game." }, { "st.savedgame", "Saved into the game as {0}." },
            { "st.undone", "Undone: {0}." }, { "st.redone", "Redone: {0}." },
            { "st.zoom", "{0} %" }, { "st.cursor", "x {0} m, y {1} m" }, { "st.mode", "Preview · {0} · {1}" },
            { "st.mode.road", "Road · {0} · {1}" },
            { "st.maderoad", "Road editable: drag it on the map or in the elevation profile." },
            { "st.droproad", "Back to the preview." },
            { "st.reshaped", "Road reshaped." },
            { "st.locked", "The hatched start and pit area is fixed." },
            { "st.issue", "Check {0} of {1}: {2}" },

            // Settings panel
            { "set.course", "Course" }, { "set.title", "Title" }, { "set.author", "Author" },
            { "set.scenery", "Scenery and layout" }, { "set.theme", "Scenery" }, { "set.layout", "Layout" },
            { "set.theme.tip", "A new track gets EIFEL CIRCUIT or TOSCANA TARMAC scenery." },
            { "set.theme.road", "Heights from the track." },
            { "set.theme.code", "Scenery {0}" },
            { "set.locked", "Fixed once the road is made." },
            { "cv.pitnote", "The hatched start and pit area is fixed." },
            { "cv.locked", "Start and pits: fixed" },
            { "sg.mapnote", "The game's map picture and numbers are updated." },
            { "err.rules", "The road doesn't meet the game's rules yet: {0}" },
            { "rule.rows", "the road has too few rows." },
            { "rule.line", "the points of row {0} aren't on one line across the road." },
            { "rule.square", "row {0} isn't square to the road." },
            { "rule.loop", "the loop isn't closed (its last row should be its first)." },
            { "rule.segments", "the road's pieces don't cover every row." },
            { "rule.length", "the stored length ({0} m) isn't the road's length ({1} m)." },
            { "rule.start", "the start or finish is off the road." },
            { "rule.zones", "the road's zones don't run from start to end." },
            { "rule.bounds", "the section boundaries are out of order or off the road." },
            { "rule.p2p", "a point-to-point road needs its start at least {0} m in and its finish at least {1} m before the end." },
            { "rule.locked", "the start and pit area moved. Undo the edits there." },
            { "set.circuit", "Circuit" }, { "set.p2p", "Point to point" },
            { "set.p2p.exp", "Point to point (experimental)" },
            { "set.p2p.note", "Experimental." },
            { "set.p2p.tip", "The game shows laps on it." },
            { "set.layout.tip", "Circuit: a loop. Point to point: start to finish." },
            { "set.lentype", "Length range" }, { "set.lentype.item", "Range {0}" }, { "set.lentype.first", "Range {0} (usual)" },
            { "set.lentype.tip", "One of the game's four length ranges" },
            { "set.length", "Length" },
            { "set.length.tip", "Position in the range, 0 to 100 %" },
            { "set.length.road", "{0}" }, { "set.length.preview", "About {0} km" },
            { "set.generation", "Generation" }, { "set.seed", "Seed" },
            { "set.seed.tip", "Same seed and settings, same track" },
            { "set.dice.tip", "New seed (Ctrl+R)" },
            { "set.random", "New seed each time" },
            { "set.random.tip", "The track changes on every visit" },
            { "set.conditions", "Conditions" }, { "set.weather", "Weather" }, { "set.time", "Time of day" },
            { "wx.0", "Unspecified" }, { "wx.1", "Sunny" }, { "wx.2", "Wet" }, { "wx.3", "Snow" },
            { "set.weather.tip", "Usual: Sunny" },
            { "set.width", "Road width" }, { "set.width.note", "Sets every section." }, { "set.mixed", "mixed" },

            { "theme.eifel", "Eifel" }, { "theme.eifel.info", "Forest, hilly" },
            { "theme.eifel_flat", "Eifel Flat" }, { "theme.eifel_flat.info", "Forest, flat" },
            { "theme.andalusia", "Andalusia" }, { "theme.andalusia.info", "Dry, rolling hills" },
            { "theme.toscana", "Toscana" }, { "theme.toscana.info", "Countryside, gentle slopes" },
            { "theme.death_valley", "Death Valley" }, { "theme.death_valley.info", "Desert, long sweeps" },

            // Sections panel
            { "sec.heading", "Sections" }, { "sec.count", "{0} of {1}" }, { "sec.name", "Section {0}" },
            { "sec.corner1", "{0} corner" }, { "sec.cornerN", "{0} corners" },
            { "sec.c", "C" }, { "sec.s", "S" }, { "sec.w", "W" }, { "sec.b", "B" },
            { "sec.add.tip", "Add a section after this one (Insert)" }, { "sec.dup.tip", "Duplicate this section (Ctrl+D)" },
            { "sec.remove.tip", "Remove this section (Del)" }, { "sec.up.tip", "Move up (Alt+Up)" }, { "sec.down.tip", "Move down (Alt+Down)" },
            { "sec.curvy", "Curviness" }, { "sec.curvy.lo", "straight" }, { "sec.curvy.hi", "twisty" },
            { "sec.curvy.tip", "How many corners" },
            { "sec.sharp", "Sharpness" }, { "sec.sharp.lo", "sweeping" }, { "sec.sharp.hi", "tight" },
            { "sec.sharp.tip", "How tight the corners are" },
            { "sec.width", "Width" }, { "sec.width.lo", "narrow" }, { "sec.width.hi", "wide" },
            { "sec.width.tip", "Road width here" },
            { "sec.bank", "Banking" }, { "sec.bank.lo", "flat" }, { "sec.bank.hi", "steep" },
            { "sec.bank.tip", "How much the corners lean in" },
            { "sec.info", "{0} long, from {1}. {2} corners, tightest {3}." },

            // Map
            { "cv.badge", "PREVIEW" },
            { "cv.badgetext.road", "Drag the road. Editing it in the game's Course Maker rebuilds it." },
            { "cv.start", "START" }, { "cv.finish", "FINISH" }, { "cv.startfinish", "START / FINISH" },
            { "cv.hover", "Section {0}  ·  {1}  ·  {2} m up" }, { "cv.radius", "radius {0} m" },
            { "cv.fast", "fast" }, { "cv.medium", "medium" }, { "cv.tight", "tight" },
            { "pf.title", "ELEVATION" }, { "pf.hover", "{0}  ·  {1} m  ·  {2} %" },
            { "pf.summary", "{0} m from the lowest point to the highest, steepest {1} %" },

            // Numbers
            { "st.length", "Length" }, { "st.corners", "Corners" }, { "st.straight", "Longest straight" },
            { "st.height", "Height difference" }, { "st.checks", "Checks" }, { "st.ok", "All clear" },
            { "st.warn1", "to look at" }, { "st.warnN", "to look at" }, { "st.note1", "note" }, { "st.noteN", "notes" },

            // Checks
            { "chk.cross", "The road crosses itself here" },
            { "chk.touch", "Two parts of the road touch here" },
            { "chk.open", "The loop doesn't close" },
            { "chk.tight", "Corner {0} is very tight ({1} m)" },
            { "chk.tightN", "{0} corners are very tight (down to {1} m)" },
            { "chk.steep", "Steepest climb {0} %" },
            { "chk.ends", "Start and finish are close together" },

            // Undo labels
            { "undo.title", "title" }, { "undo.author", "author" }, { "undo.theme", "scenery" }, { "undo.layout", "layout" },
            { "undo.length", "length" }, { "undo.seed", "seed" }, { "undo.random", "new seed each time" },
            { "undo.weather", "weather" }, { "undo.time", "time of day" }, { "undo.width", "road width" },
            { "undo.curvy", "curviness" }, { "undo.sharp", "sharpness" }, { "undo.secwidth", "section width" }, { "undo.bank", "banking" },
            { "undo.add", "add section" }, { "undo.dup", "duplicate section" }, { "undo.remove", "remove section" },
            { "undo.move", "move section" },
            { "undo.pull", "pull the road" }, { "undo.smooth", "smooth the road" }, { "undo.lift", "raise or lower the road" },
            { "undo.makeroad", "make the road editable" }, { "undo.droproad", "back to the preview" },

            // Above the map
            { "ob.road", "ROAD" }, { "ob.pull", "Pull" }, { "ob.smooth", "Smooth" },
            { "ob.tool.tip", "Pull: drag the road. Smooth: rub along it. (Ctrl+1, Ctrl+2)" },
            { "ob.reach", "Reach" }, { "ob.reach.tip", "How far an edit spreads along the road" },
            { "ob.make", "Make road editable" },
            { "ob.make.tip", "Ctrl+E" },
            { "ob.drop", "Back to the preview" }, { "ob.drop.tip", "Drops the road" },
            { "ob.preview", "Preview from the settings and seed." },
            { "ask.drop.title", "Back to the preview" },
            { "ask.drop.game", "Drop the road stored in the game's track? Undo brings it back." },
            { "ask.drop.edited", "Drop your edited road? Undo brings it back." },
            { "ask.drop.yes", "Show preview" },

            // Files
            { "dlg.filter", "GT5 Course Maker tracks (*.gt5track)|*.gt5track|All files (*.*)|*.*" },
            { "dlg.openfilter", "Tracks (*.gt5track, *.pwy, *.zip)|*.gt5track;*.pwy;*.zip|GT5 Course Maker tracks (*.gt5track)|*.gt5track|The game's track files (*.pwy)|*.pwy|Shared tracks (*.zip)|*.zip|All files (*.*)|*.*" },
            { "dlg.zip", "Shared track (*.zip)|*.zip" },
            { "dlg.png", "PNG picture (*.png)|*.png" },
            { "dlg.open", "Open a track" }, { "dlg.save", "Save the track" },
            { "dlg.thumbs", "Folder for the two pictures (L and M):" },
            { "err.missing", "{0} isn't there any more." },
            { "err.open", "{0} couldn't be opened.\n\n{1}" },
            { "err.save", "{0} couldn't be saved.\n\n{1}" },
            { "err.opengame", "{0} couldn't be opened.\n\n{1}" },
            { "err.savegame", "{0} couldn't be saved into the game.\n\n{1}" },
            { "err.notproject", "It isn't a GT5 Course Maker track, or it is damaged." },
            { "err.denied", "Windows didn't allow it: read-only file or protected folder." },
            { "err.notpwy", "It isn't a GT5 track file, or it is damaged." },
            { "err.pwykey", "Unknown game version. Put that game's decrypted EBOOT.elf in GT5\\input." },
            { "err.notzip", "It isn't a shared track: there is no course.pwy in it." },
            { "err.helper", "The game's track list couldn't take the track:\n\n{0}" },
            { "err.helperslow", "It took too long and was stopped. Nothing more changed." },
            { "err.savebusy", "Another window is changing this save. Try again when it's done." },
            { "app.already", "GT5 Course Maker is already open. Use File > Open there." },
            { "err.general", "That didn't work:\n\n{0}\n\nYour track is still open. Save it under a new name." },

            // The game's files
            { "region.eu", "Europe" }, { "region.us", "North America" }, { "region.asia", "Asia" }, { "region.jp", "Japan" }, { "region.other", "Game" },
            { "og.title", "Open from game" }, { "og.heading", "Tracks saved in the game" }, { "og.open", "Open" },
            { "og.nopic", "no picture" },
            { "og.empty", "No tracks in the game yet." },
            { "og.nogame", "Game not found." },
            { "og.nogame.long", "Game not found. Open GT5 Course Maker from the launcher." },
            { "og.nosave", "The game has no saved data yet." },
            { "og.nosave.long", "No saved data yet. Play the game once first." },
            { "og.note", "" },
            { "sg.title", "Save to game" }, { "sg.heading", "Save into the game" }, { "sg.save", "Save" },
            { "sg.summary", "{0}, {1}.\n{2}" },
            { "sg.what.preview", "Road: from the preview." },
            { "sg.what.made", "Road: from the preview." },
            { "sg.what.edited", "Road: edited here." },
            { "sg.what.game", "Road: unchanged." },
            { "sg.what.circuit", "Road: real circuit (© OpenStreetMap contributors)." },

            // New from a real circuit (Circuits.cs)
            { "m.circuit", "New from a &real circuit..." },
            { "rc.title", "New from a real circuit" }, { "rc.heading", "Real circuits" },
            { "rc.intro", "Built on one of your tracks: it gives the scenery, start and pits." },
            { "rc.base", "Build on" },
            { "rc.base.none", "No circuit of yours yet. Make one in the game's Course Maker first." },
            { "rc.base.note", "Your track stays as it is." },
            { "rc.build", "Build" }, { "rc.none", "No circuits found." },
            { "rc.credit", "Map data © OpenStreetMap contributors (Open Database License)." },
            { "rc.info", "{0}\n{1}\n{2}, {3} corners, longest straight {5} m\nHeight difference {4} m, road width {7}\nIn {6}" },
            { "rc.data", "Road from OpenStreetMap, heights from {0}." },
            { "rc.data.flat", "Road from OpenStreetMap, flat (no height data)." },
            { "rc.done", "{0} built on {1}." },
            { "rc.err", "{0} couldn't be built: {1}" },
            { "rc.err.file", "This circuit file can't be read." },
            { "rc.err.base", "That track's road can't be read." },
            { "rc.err.p2p", "Pick a circuit (a loop) to build on." },
            { "rc.start", "Start on the longest straight, {0} m from the real line." },
            { "rc.err.start", "Pick a track made in the game's Course Maker." },
            { "rc.err.fit", "no straight is long enough for the start and pits." },
            { "sg.game", "Game" }, { "sg.as", "Save as" }, { "sg.new", "A new track" }, { "sg.replace", "Replace a track" },
            { "sg.nothing", "No tracks in the game to replace." },
            { "sg.full", "The game's track list is full." },
            { "sg.target.new", "Nothing in the game is replaced." },
            { "sg.target.replace", "Replaces {0}. A copy is kept in coursemaker_backups." },
            { "sg.ask", "Replace \"{0}\" ({1})? A copy is kept in GT5\\coursemaker_backups." },
            { "sg.replace.yes", "Replace" },
            { "sg.keepnote", "Editing it in the game's Course Maker loses this shape." },
            { "sg.nohelper", "New tracks need GT5\\scripts\\course_tracks.py: update first, or replace a track." },
            { "sg.nohelper.short", "New tracks need an update first. Replace a track instead." },
            { "sg.running", "Close the game first." },
            { "sg.done", "\"{0}\" is in the game as {1}." },
            { "sg.listold", "The game's list may still show the old title and numbers." },
            { "sg.notlisted", "Not in the game's track list, so it may not show. Save it as a new track." },
            { "sg.backup", "The old track is in GT5\\coursemaker_backups." },

            // About and help
            { "about.title", "About GT5 Course Maker" }, { "about.version", "Version {0}" },
            { "about.text", "Track editor for the Gran Turismo 5 PC recompilation.\n\nFan-made. Not connected with Sony Interactive Entertainment or Polyphony Digital." },
            { "help.title", "How it works" }, { "help.heading", "Making a track" },
            { "help.text", "1. Open a track from the game, or start from the preview.\n2. Drag the road on the map; drag the elevation profile for heights.\n3. Save to game.\n\nEditing the track in the game's Course Maker builds the road again from the settings." },
            { "help.keys", "Keys" },
            { "help.keylist", "Ctrl+N / O / S|New, open, save\nCtrl+Z / Ctrl+Y|Undo, redo\nCtrl+R|New seed\nCtrl+E|Make the road editable\nCtrl+1 / Ctrl+2|Road tool: pull, smooth\nInsert / Ctrl+D / Del|Add, duplicate, remove a section\nAlt+Up / Alt+Down|Move the section\nPage Up / Page Down|Pick the section before or after\nCtrl++ / Ctrl+- / Ctrl+0|Zoom in, zoom out, fit the track\nArrow keys (on the map)|Move the map\nCtrl+Shift+O / G|Open from the game, save to the game" },
            { "help.mouse", "Mouse" },
            { "help.mouselist", "Mouse wheel|Zoom\nDrag the background|Move the map\nDouble-click the background|Fit the track\nDrag the road|Pull or smooth it\nDrag the elevation profile|Raise or lower the road\nRight-click a section|Add, duplicate, remove or move it\nDrop a file on the window|Open it" },

            // The start card on the map, when the program opens
            { "start.title", "Get started" },
            { "start.game", "Open a track from the game" },
            { "start.game.sub", "" },
            { "start.circuit", "New from a real circuit" },
            { "start.circuit.sub", "Built on one of your tracks" },
            { "start.preview", "Start from this preview" },
            { "start.preview.sub", "" },
            { "start.recent", "Recent" },

            // More tooltips
            { "sec.list.tip", "C curviness, S sharpness, W width, B banking. Drag to move." },
            { "st.checks.tip", "Click to show each check on the map" },
            { "sec.kept", "kept with the road" },
            { "unit.km", "km" }, { "unit.m", "m" },
            { "pf.tip", "Drag up or down to change the height" },
        };

        static Dictionary<string, string> local;

        public static string Get(string key)
        {
            string s;
            if (local != null && local.TryGetValue(key, out s)) return s;
            return En.TryGetValue(key, out s) ? s : key;
        }

        public static string Lang = "en";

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
