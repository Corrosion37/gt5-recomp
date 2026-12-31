// The mods, without a window: what is installed (mods in GT5\mods, the GT5 Master Mod and what goes over it, texture packs, themes), on and
// off, the order, adding a file of any of these kinds, sharing, and the lists of what can be had (the shared mods' list, RPCS3's patches,
// the Master Mod's newest version). The scripts in GT5\scripts do the work and check the files.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Net;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Web.Script.Serialization;

namespace Gt5Launcher
{
    // A mod in GT5\mods as the shared mods' list sees it. Sha: the list's zip it was installed from ("" when it came some other way).
    class ModHere { public string Name = "", Folder = "", Version = "", Sha = ""; public bool Code; }

    class Mods
    {
        readonly Hub A;
        Paths P { get { return A.P; } }
        Settings S { get { return A.S; } }
        public event Action Changed = delegate { };  // a mod came, went or changed, or a list arrived
        public Mods(Hub a) { A = a; }
        void Now() { asked = null; list = null; Changed(); }
        public void Touch() { Now(); }
        bool Ready(string script) { if (ModTools.Ready(P, script)) return true; A.Say(T.Get("t.missing")); return false; }

        // -- the mods in GT5\mods ------------------------------------------------------------------------------------------
        List<ModInfo> list; string listSig;
        // In the game's order (GT5\mods\order.txt, top first): where two mods change the same thing the higher one wins.
        public List<ModInfo> List()
        {
            string sig = Files();
            if (list == null || sig != listSig) { list = InOrder(Read()); listSig = sig; }
            return list;
        }
        // The port's own: the name of the window that makes it.
        static readonly string[] Own = { "car-stats", "engine-swap", "event-changes", "shuffled-career", "real-prices" }, OwnNames = { "mk.cars", "mk.engines", "mk.events", "mk.shuffle", "mod.real-prices" };
        List<ModInfo> Read()
        {
            var l = new List<ModInfo>();
            try
            {
                if (!Directory.Exists(P.Mods)) return l;
                var js = new JavaScriptSerializer();
                foreach (var dir in Directory.GetDirectories(P.Mods))
                {
                    string f = Path.Combine(dir, "mod.json");
                    if (!File.Exists(f)) continue;
                    try
                    {
                        var d = js.Deserialize<Dictionary<string, object>>(File.ReadAllText(f));
                        string name = ModTools.Str(d, "name"); if (name == "") name = Path.GetFileName(dir);
                        // The frame rate setting's own two.
                        if (name.Equals("unlock-fps", StringComparison.OrdinalIgnoreCase) || name.Equals("half-rate", StringComparison.OrdinalIgnoreCase)) continue;
                        int at = Array.IndexOf(Own, name.ToLowerInvariant()); bool own = at >= 0;
                        var m = new ModInfo { Name = own ? T.Get(OwnNames[at]) : name, Default = ModTools.True(d, "default"), Switch = "GT5_MOD_" + name.Replace("-", "_").ToUpperInvariant(),
                                              Dir = dir, Folder = Path.GetFileName(dir), Source = ModTools.Str(d, "source"), Title = ModTools.Str(d, "title"),
                                              Code = ModTools.Has(d, "patches"), Data = ModTools.Has(d, "data"), Cars = d.ContainsKey("cars"), Events = d.ContainsKey("events"), Values = ModValue.ListFrom(d) };
                        m.Ours = own;
                        if (!m.Ours) { m.Author = Short(ModTools.Str(d, "author"), 60); m.Version = Short(ModTools.Str(d, "version"), 20); }
                        if (m.Title != "" && !m.Ours) m.Name = Short(m.Title, 80);
                        string files = Path.Combine(dir, "files");
                        try { m.Files = Directory.Exists(files) && Directory.GetFiles(files, "*", SearchOption.AllDirectories).Length > 0; } catch { }
                        l.Add(m);
                    }
                    catch { }
                }
            }
            catch { }
            return l;
        }
        static string Short(string s, int n) { s = s.Replace("\r", " ").Replace("\n", " ").Trim(); return s.Length > n ? s.Substring(0, n) : s; }

        string OrderFile { get { return Path.Combine(P.Mods, "order.txt"); } }
        List<ModInfo> InOrder(List<ModInfo> mods)
        {
            mods.Sort(delegate (ModInfo a, ModInfo b) { return string.CompareOrdinal(a.Folder, b.Folder); });
            var l = new List<ModInfo>();
            try
            {
                if (File.Exists(OrderFile))
                    foreach (string raw in File.ReadAllLines(OrderFile, Encoding.UTF8))
                    {
                        string line = raw.Trim();
                        if (line == "" || line.StartsWith("#")) continue;
                        var m = mods.Find(delegate (ModInfo x) { return !l.Contains(x) && x.Folder.Equals(line, StringComparison.OrdinalIgnoreCase); });
                        if (m != null) l.Add(m);
                    }
            }
            catch { }
            foreach (var m in mods) if (!l.Contains(m)) l.Add(m);
            return l;
        }
        public void Move(ModInfo m, int by)
        {
            var l = new List<ModInfo>(List()); int i = l.IndexOf(m), to = i + by;
            if (i < 0 || to < 0 || to >= l.Count) return;
            l.RemoveAt(i); l.Insert(to, m);
            var sb = new StringBuilder("# The order of the mods, top first: where two mods change the same thing, the one higher up wins. The launcher's Mods page writes this file.\r\n");
            foreach (var x in l) sb.Append(x.Folder).Append("\r\n");
            if (!A.Look) try { File.WriteAllText(OrderFile, sb.ToString(), new UTF8Encoding(false)); } catch (Exception e) { A.Say(e.Message); return; }
            Now();
        }
        // The mods there and when each last changed, and when the order did.
        string Files()
        {
            var sb = new StringBuilder(T.Lang);
            try
            {
                if (Directory.Exists(P.Mods))
                    foreach (var d in Directory.GetDirectories(P.Mods))
                    {
                        string f = Path.Combine(d, "mod.json");
                        sb.Append('|').Append(Path.GetFileName(d)).Append(File.Exists(f) ? File.GetLastWriteTimeUtc(f).Ticks : 0);
                    }
                sb.Append("|order").Append(File.Exists(OrderFile) ? File.GetLastWriteTimeUtc(OrderFile).Ticks : 0);
            }
            catch { }
            return sb.ToString();
        }

        public bool IsOn(ModInfo m) { string v = S.Get(m.Switch); return v == "" ? m.Default : v == "1"; }
        public void Set(ModInfo m, bool on) { S.Set(m.Switch, on ? "1" : "0"); A.Save(); }
        // The folders of the mods that are on.
        public List<string> On() { var l = new List<string>(); foreach (var m in List()) if (IsOn(m)) l.Add(m.Folder); return l; }
        // A set of mods taken (mod_profile.py use): the switches it answered.
        public void SetAll(Dictionary<string, object> sw)
        {
            foreach (var kv in sw)
            {
                string v = Convert.ToString(kv.Value, CultureInfo.InvariantCulture);
                if (kv.Key.StartsWith("GT5_MOD_", StringComparison.Ordinal) && (v == "1" || v == "0")) S.Set(kv.Key, v);
            }
            A.Save(); Now();
        }
        // null when it went, else why not.
        public string Remove(ModInfo m)
        {
            if (A.Game.Up) return T.Get("fail.game");
            if (A.Look) return null;
            try { if (Directory.Exists(m.Dir)) Directory.Delete(m.Dir, true); } catch (Exception e) { return e.Message; }
            S.V.Remove(m.Switch); A.Save();
            var all = Listed(); bool had = false;
            foreach (string k in new List<string>(all.Keys)) if (ModTools.Str(all[k], "folder").Equals(m.Folder, StringComparison.OrdinalIgnoreCase)) { all.Remove(k); had = true; }
            if (had) WriteListed(all);
            Now();
            if (m.Code) Build();
            return null;
        }
        // The mods that change the game's code are built into it (update.ps1 -Mods; about ten minutes).
        public void Build()
        {
            if (A.Look || !File.Exists(P.Update)) return;
            var j = new HelperJob { TitleKey = "j.build", Script = P.Update, Log = "update-mods", Bar = new UpdateSteps(DateTime.Now) };
            j.Args.Add("-Mods");
            j.Ended = delegate { Now(); };
            A.Run(j);
        }

        // What mod_tool.py says about each on this copy of the game: whether it fits, and whether its code is in the game yet.
        class State { public bool? Fits, Built; public string Mistake = ""; }
        readonly Dictionary<string, State> states = new Dictionary<string, State>(StringComparer.OrdinalIgnoreCase);
        string asked, eboot = "";
        public void Ask()
        {
            string sig = Files();
            if (A.Look || sig == asked || !ModTools.Ready(P, ModTools.Tool(P))) return;
            asked = sig;
            ModTools.Run(null, P, new List<string> { ModTools.Tool(P), "status", "--json" }, delegate (int code, string o, string e)
            {
                if (sig != Files()) return;
                var r = ModTools.Json(o); if (r == null) return;
                states.Clear();
                foreach (var d in ModTools.Rows(r, "mods"))
                {
                    object v; var st = new State { Mistake = ModTools.Str(d, "mistake") };
                    if (d.TryGetValue("fits", out v) && v is bool) st.Fits = (bool)v;
                    if (d.TryGetValue("built", out v) && v is bool) st.Built = (bool)v;
                    if (ModTools.Str(d, "folder") != "") states[ModTools.Str(d, "folder")] = st;
                }
                eboot = ModTools.Str(r, "eboot");
                Changed();
            });
        }
        State Of(ModInfo m) { State s; return states.TryGetValue(m.Folder, out s) ? s : new State(); }
        public bool Fits(ModInfo m) { return Of(m).Fits != false; }
        public bool Broken(ModInfo m) { return Of(m).Mistake != ""; }
        public bool NeedsBuild(ModInfo m) { var s = Of(m); return m.Code && s.Built == false && s.Fits != false && s.Mistake == ""; }

        // An RPCS3 patch's own setting: the mod is made again with it.
        public void SetValue(ModInfo m, ModValue v, string value)
        {
            if (value == v.Value) return;
            string was = v.Value; v.Value = value;
            if (A.Look) return;
            Patches(delegate (string err)
            {
                if (err != null) { v.Value = was; A.Say(err); return; }
                var vals = new Dictionary<string, string>(); foreach (var o in m.Values) vals[o.Name] = o.Value;
                ModTools.Run(null, P, ModTools.AddArgs(P, m.Title, vals), delegate (int code, string o, string e)
                {
                    if (code != 0) { if (v.Value == value) v.Value = was; A.Say(ModTools.LastLine(o, e)); return; }
                    Now(); if (m.Code) Build();
                });
            });
        }

        // The mod as a zip for others. Not an RPCS3 patch (its authors' work), nor one with a files folder (a zip doesn't carry it).
        public static bool CanShare(ModInfo m) { return m.Source != "rpcs3" && !m.Files; }
        static readonly string[] Ours = { "car-stats", "event-changes", "real-prices", "engine-swap" };
        public void Share(ModInfo m)
        {
            if (!Ready(ModTools.Tool(P))) return;
            // The port's own names can't be a shared mod's: the zip's name becomes it.
            bool own = Array.IndexOf(Ours, m.Folder.ToLowerInvariant()) >= 0; string name = own ? "my-" + m.Folder.ToLowerInvariant() : m.Folder;
            string file = Files2.Save("Mod|*.zip", name + ".zip"); if (file == null) return;
            var args = new List<string> { ModTools.Tool(P), "export", m.Folder, file, "--json" };
            if (own)
            {
                string n = Regex.Replace(Path.GetFileNameWithoutExtension(file).ToLowerInvariant(), "[^a-z0-9]", "-").Trim('-');
                if (n.Length > 40) n = n.Substring(0, 40).Trim('-');
                if (n == "" || Array.IndexOf(Ours, n) >= 0 || n == "half-rate" || n == "unlock-fps") n = name;
                args.Add("--as"); args.Add(n);
            }
            ModTools.Run(null, P, args, delegate (int code, string o, string e)
            {
                var r = ModTools.Json(o);
                if (code != 0 || !ModTools.True(r, "ok")) { A.Say(ModTools.Why(r, "mods.share.f.", "mods.in.f.other", o, e)); return; }
                Files2.Show(file);
            });
        }

        // -- a file of any kind ----------------------------------------------------------------------------------------------
        public void Add()
        {
            if (!A.Free()) return;
            string[] f = Files2.Open("Mods|*.zip;*.pkg", true);
            if (f == null || f.Length == 0) return;
            if (f[0].EndsWith(".pkg", StringComparison.OrdinalIgnoreCase)) A.Version.Packages(f); else Add(f[0]);
        }
        // What a zip is, by the names in it: "mod", "game" (a mod of the game's files, or the Sound mod), "livery", "theme", "textures".
        public static string KindOf(List<string> names)
        {
            if (names == null) return "";
            bool pictures = false;
            foreach (string n in names)
            {
                string f = n.Substring(n.LastIndexOf('/') + 1).ToLowerInvariant();
                if (f == "mod.json") return "mod";
                if (f == "livery.json") return "livery";
                if (f == "theme.json") return "theme";
                if (n.StartsWith("PDIPFS/", StringComparison.OrdinalIgnoreCase) || n.IndexOf("/PDIPFS/", StringComparison.OrdinalIgnoreCase) >= 0) return "game";
                if (f.EndsWith(".dds") || f.EndsWith(".png")) pictures = true;
            }
            return pictures ? "textures" : "game";
        }
        public void Add(string zip)
        {
            List<string> names = null;
            try { names = MiniZip.Names(zip); } catch { }
            switch (KindOf(names))
            {
                case "": A.Say(T.Get("mods.in.f.nozip")); break;
                case "mod": Install(zip, false, null, null); break;
                case "livery": TexPack("m.livery", null, "livery-install", zip); break;
                case "theme": AddTheme(zip); break;
                case "textures":
                    var j = new HelperJob { TitleKey = "m.textures", Script = A.Script("add_texpack.ps1"), Log = "add_texpack" };
                    j.Args.Add(zip);
                    j.Explain = delegate (string l, bool worked) { return worked ? null : l.StartsWith("This zip has no texture files") ? "tex.f.none" : l.StartsWith("A pack named") ? "tex.f.there" : null; };
                    j.Ended = delegate { Now(); };
                    Start(j); break;
                default: GameMod(zip, null); break;
            }
        }
        void Start(HelperJob j) { if (!File.Exists(j.Script) && !A.Look) { A.Say(T.Get("t.missing")); return; } A.Run(j); }

        // mod_tool.py checks a mod's zip against this copy of the game and puts it in GT5\mods. sha: a zip from the list, which has to be that file.
        public void Install(string zip, bool replace, string sha, Action<string> done)
        {
            if (!Ready(ModTools.Tool(P))) return;
            var args = new List<string> { ModTools.Tool(P), "install", zip, "--json" };
            if (replace) args.Add("--replace");
            if (!string.IsNullOrEmpty(sha)) { args.Add("--sha256"); args.Add(sha); }
            ModTools.Run(null, P, args, delegate (int code, string o, string e)
            {
                var r = ModTools.Json(o); string why = ModTools.Str(r, "why");
                if (code != 0 || !ModTools.True(r, "ok"))
                {
                    if (!replace && why == "there" && done == null)
                        A.Shell.Ask(T.Get("m.again"), null, T.Get("b.replace"), T.Get("b.cancel"), delegate { Install(zip, true, sha, null); }, null);
                    else { string line = why == "hash" ? T.Get("mb.bad") : ModTools.Why(r, "mods.in.f.", "mods.in.f.other", o, e); if (done != null) done(line); A.Say(line); }
                    return;
                }
                object fits; bool other = r.TryGetValue("fits", out fits) && fits is bool && !(bool)fits;
                if (done != null) done(null);
                Now(); Ask();
                var m = List().Find(delegate (ModInfo i) { return i.Folder.Equals(ModTools.Str(r, "name"), StringComparison.OrdinalIgnoreCase); });
                if (m != null && !other && !replace && !IsOn(m)) { Set(m, true); Changed(); }       // who adds a mod wants it
                if (other) A.Say(T.Get("m.other")); else if (ModTools.True(r, "code")) Build();
            });
        }

        // -- the game's own files: the Master Mod and what goes over it ------------------------------------------------------
        const string DebugCam = "Debug_Cam_Addon", SoundMod = "GT5_Sound_mod";
        string ModScript { get { return A.Script("install_mod.ps1"); } }
        // The update data a mod is in (its USRDIR), and the mod's name; null when there is none.
        string Usr(out string mod)
        {
            mod = "";
            try
            {
                string games = Path.Combine(P.Gt5, "hdd0", "game");
                if (Directory.Exists(games))
                    foreach (string g in Directory.GetDirectories(games))
                    {
                        string usr = Path.Combine(g, "USRDIR"), f = Path.Combine(usr, "mod_installed.txt");
                        if (!File.Exists(f)) continue;
                        foreach (string l in File.ReadLines(f)) if (l.StartsWith("mod:")) { mod = l.Substring(4).Trim(); break; }
                        return usr;
                    }
            }
            catch { }
            return null;
        }
        static bool Master(string mod) { return mod.IndexOf("Master_Mod", StringComparison.OrdinalIgnoreCase) >= 0; }
        // Its name for the list, and its version: "GT5 Master Mod" and "2.0.1"; both "" when none is installed.
        public string GameModName(out string version)
        {
            string mod; version = "";
            if (Usr(out mod) == null) return "";
            var m = Regex.Match(mod, Master(mod) ? @"Master_Mod_[vV]?(\d+(?:[._]\d+)*)" : @"[vV]?(\d+(?:[._]\d+)+)");      // ("GT5_2.11_Master_Mod_2.0.1_...")
            if (m.Success) version = m.Groups[1].Value.Replace('_', '.');
            return Master(mod) ? "GT5 Master Mod" : mod == "" ? "?" : mod.Replace('_', ' ');
        }
        // "" when it can't be had here, "none" when its file is still missing, "on", "off". zip: the Master Mod's own, for its Debug camera.
        public string Addon(string name, out string zip)
        {
            zip = null; string mod, usr = Usr(out mod);
            if (usr == null || !Master(mod)) return "";
            try
            {
                string on = Path.Combine(usr, "addon_installed.txt"), kept = Path.Combine(usr, "mod_addons", name);
                if (File.Exists(on) && Array.IndexOf(File.ReadAllLines(on), "addon: " + name) >= 0) return "on";
                if (name == SoundMod) return File.Exists(Path.Combine(kept, "from.txt")) && File.Exists(Path.Combine(kept, "files.zip")) ? "off" : "none";
                string data = Path.Combine(kept, "PDIPFS");
                if (File.Exists(Path.Combine(kept, "from.txt")) && Directory.Exists(data) && Directory.GetFiles(data, "*", SearchOption.AllDirectories).Length > 0) return "off";
                if (mod.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0) return "";
                string z = Path.Combine(P.Root ?? P.Gt5, "downloads", "mods", mod + ".zip");
                if (!File.Exists(z)) return "";
                // The zip's list of files, read once per zip.
                string sig = z + "|" + File.GetLastWriteTimeUtc(z).Ticks;
                if (sig != camZip)
                {
                    camZip = sig; camThere = false;
                    var names = MiniZip.Names(z);
                    if (names != null) foreach (string n in names) if (n.StartsWith(DebugCam + "/PDIPFS/") && !n.EndsWith("/")) { camThere = true; break; }
                }
                if (!camThere) return "";
                zip = z; return "off";
            }
            catch { return ""; }
        }
        string camZip; bool camThere;
        public string DebugCamera { get { string z; return Addon(DebugCam, out z); } }
        public string Sounds { get { string z; return Addon(SoundMod, out z); } }
        public void SetDebugCamera(bool on) { SetAddon(DebugCam, on); }
        public void SetSounds(bool on) { SetAddon(SoundMod, on); }
        void SetAddon(string name, bool on)
        {
            if (!A.Free()) { Changed(); return; }
            string zip; Addon(name, out zip);
            var j = new HelperJob { TitleKey = name == DebugCam ? "m.debugcam" : "m.sound", StartKey = on ? "st.install" : "st.remove", Script = ModScript, Log = "install_mod-addon", NoCancel = true };
            j.Args.Add("-Addon"); j.Args.Add(name);
            if (!on) j.Args.Add("-Off"); else if (zip != null) { j.Args.Add("-Zip"); j.Args.Add(zip); }
            j.Explain = AddonWhy;
            j.Ended = delegate { Now(); };
            Start(j);
        }
        // A zip of the game's files put over the game's update data; null: the one there taken out.
        public void GameMod(string zip, Action<bool> then)
        {
            if (!A.Free() || A.Version.Unfinished("cut")) return;
            var j = new HelperJob { TitleKey = "j.mod", StartKey = zip == null ? "st.remove" : "st.start", Script = ModScript, Log = zip == null ? "install_mod-remove" : "install_mod" };
            j.Args.Add(zip ?? "-Remove");
            j.Explain = delegate (string l, bool worked)
            {
                if (worked) return null;
                if (l.StartsWith("This mod doesn't fit")) return "mod.nofit";
                if (l.StartsWith("This install has no game update data")) return "mod.noupdate";
                if (l.StartsWith("The GT5 Sound mod needs")) return "mod.needmm";
                if (l.StartsWith("The GT5 Sound mod was made for another")) return "mod.sndver";
                if (l.StartsWith("This is one part of the GT5 Sound mod")) return "mod.sndpart";
                if (l.Contains("isn't a mod this can install") || l.Contains("isn't a zip that can be read")) return "mod.notmod";
                return AddonWhy(l, false);
            };
            j.Ended = delegate (bool ok) { Now(); if (then != null) then(ok); };
            Start(j);
        }
        // install_mod.ps1's words for an add-on, as a text of ours.
        public static string AddonWhy(string l, bool worked)
        {
            if (worked) return null;
            if (l.Contains("is missing from PDIPFS_before_addon")) return "fix.again";
            if (l.StartsWith("The mod is only half installed")) return "mod.needmm";
            if (l.StartsWith("The save couldn't be backed up first")) return "save.nobackup";
            if (l.StartsWith("Not enough free space")) return "mod.space";
            return null;
        }

        // The Master Mod's newest version, as master_mod.ps1 -Show has it from the mod's site.
        public string MasterHere = "", MasterNewest = ""; string masterGame = ""; bool masterAsked;
        public void AskMaster()
        {
            string script = A.Script("master_mod.ps1");
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_MASTER_FILE");
            if (!string.IsNullOrEmpty(test)) { TakeMaster(File.ReadAllText(test)); return; }
            if (A.Look || masterAsked || !File.Exists(script) || A.Busy) return;
            masterAsked = true; var ui = SynchronizationContext.Current; string gt5 = P.Gt5;
            ThreadPool.QueueUserWorkItem(delegate
            {
                string o = "";
                try
                {
                    var psi = new ProcessStartInfo("powershell.exe", "-NoProfile -NonInteractive -ExecutionPolicy Bypass -File " + HelperProcess.Quote(script) + " -Show -Gt5 " + HelperProcess.Quote(gt5))
                    { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, StandardOutputEncoding = Encoding.UTF8 };
                    using (var p = Process.Start(psi)) o = p.StandardOutput.ReadToEnd();     // (its own time limit: about 20 s when the site doesn't answer)
                }
                catch { }
                if (ui != null) ui.Post(delegate { TakeMaster(o); Changed(); }, null);
            });
        }
        void TakeMaster(string shown)
        {
            MasterHere = MasterNewest = masterGame = "";
            foreach (string raw in shown.Split('\n'))
            {
                string l = raw.Trim();
                if (l.StartsWith("mmver=")) MasterHere = l.Substring(6);
                else if (l.StartsWith("newest=")) MasterNewest = l.Substring(7);
                else if (l.StartsWith("version=")) masterGame = l.Substring(8);
            }
        }
        public bool MasterIsNewer { get { return MasterNewest != "" && MasterHere != "" && MasterNewest != MasterHere; } }
        // In one go: the game to 2.11 when it isn't there, the newest Master Mod for this copy of the game, then the build for 2.11.
        public void GetMaster()
        {
            if (!A.Free() || A.Version.Unfinished("cut")) return;
            string v = A.Version.Now;
            if (v == "" || v == "02.11") { FetchMaster(false, 0, 1); return; }
            // One bar for all three, each with its share of the time.
            double a = VersionSteps.Install + 300, b = a + MasterSteps.Secs, all = b + SetupSteps.Secs;
            A.Version.To("02.11", new VersionSteps(DateTime.Now) { Last = a / all }, delegate (bool ok, bool build) { if (ok) FetchMaster(build, a / all, build ? b / all : 1); });
        }
        void FetchMaster(bool build, double first, double last)
        {
            var j = new HelperJob { TitleKey = "m.master", Script = A.Script("master_mod.ps1"), Log = "master_mod", Bar = new MasterSteps(DateTime.Now) { First = first, Last = last } };
            j.Args.Add("-Get");
            j.Explain = delegate (string l, bool worked)
            {
                if (worked) return null;
                if (l.StartsWith("The game isn't at update 2.11")) return "mm.not211";
                if (l.Contains("couldn't be reached") || l.StartsWith("Downloading the Master Mod didn't work") || l.StartsWith("The download isn't a zip")) return "mm.net";
                if (l.StartsWith("This mod doesn't fit")) return "mod.nofit";
                return AddonWhy(l, false);
            };
            // The version changed for the mod: the game is built for it either way.
            j.Ended = delegate (bool ok)
            {
                masterAsked = false; Now();
                string why = A.Work.Sentence;
                if (!build) { AskMaster(); if (ok) MasterIn(); return; }
                A.Version.Build(last, delegate (bool built) { if (!built) return; if (ok) MasterIn(); else if (why != "") A.Work.Ready = T.Get("m.master") + ": " + why; });
            };
            Start(j);
        }
        // It is in, and the game is built for it.
        void MasterIn() { string v, name = GameModName(out v); if (name == "GT5 Master Mod") A.Work.Ready = string.Format(T.Get("ver.in"), (name + " " + v).Trim()); }

        // A change of the game's files that was cut short (Cancel, a crash, a power cut): "mod", the add-on's name, or null. install_mod.ps1 has
        // an "unfinished:" line in its list from the first file to the last; before it had one, the first or the last file is missing then.
        public string CutShort()
        {
            try
            {
                string name, usr = Usr(out name);
                if (usr == null) return null;
                foreach (string l in File.ReadLines(Path.Combine(usr, "mod_installed.txt")))
                {
                    if (l.StartsWith("unfinished: ", StringComparison.Ordinal)) return "mod";
                    if (l.StartsWith("+ ", StringComparison.Ordinal) || l.StartsWith("* ", StringComparison.Ordinal)) break;
                }
                string on = Path.Combine(usr, "addon_installed.txt");
                if (!File.Exists(on)) return null;
                string add = null, first = null, last = null;
                foreach (string l in File.ReadLines(on))
                {
                    if (l.StartsWith("+ ", StringComparison.Ordinal)) { last = l; if (first == null) first = l; }
                    else if (l.StartsWith("addon: ", StringComparison.Ordinal)) add = l.Substring(7).Trim();
                    else if (l.StartsWith("unfinished: ", StringComparison.Ordinal)) return add;
                }
                if (add == null || first == null) return null;
                foreach (string l in new[] { first, last }) if (!File.Exists(Path.Combine(usr, "PDIPFS", l.Substring(2).Trim().Replace('/', '\\')))) return add;
            }
            catch { }
            return null;
        }

        // -- texture packs, HD textures, liveries, themes ---------------------------------------------------------------------
        public string Textures(string sub) { return Path.Combine(P.Gt5, "textures", sub); }
        static List<string> Folders(string root, string with)
        {
            var l = new List<string>();
            try { if (Directory.Exists(root)) foreach (var d in Directory.GetDirectories(root)) if (with == null || File.Exists(Path.Combine(d, with))) l.Add(Path.GetFileName(d)); } catch { }
            l.Sort(StringComparer.OrdinalIgnoreCase);
            return l;
        }
        // Each pack and whether the game uses it.
        public List<KeyValuePair<string, bool>> Packs()
        {
            var l = new List<KeyValuePair<string, bool>>();
            foreach (string n in Folders(Textures("replace"), null)) l.Add(new KeyValuePair<string, bool>(n, true));
            foreach (string n in Folders(Textures("off"), null)) l.Add(new KeyValuePair<string, bool>(n, false));
            l.Sort(delegate (KeyValuePair<string, bool> a, KeyValuePair<string, bool> b) { return string.Compare(a.Key, b.Key, StringComparison.OrdinalIgnoreCase); });
            return l;
        }
        public void SetPack(string name, bool on)
        {
            if (A.Look) return;
            string to = Path.Combine(Textures(on ? "replace" : "off"), name);
            A.HdPack.Stop();
            try { Directory.CreateDirectory(Path.GetDirectoryName(to)); Directory.Move(Path.Combine(Textures(on ? "off" : "replace"), name), to); }
            catch (Exception e) { A.Say(e.Message); Changed(); }
            A.HdPack.Look();
        }
        public void RemovePack(string name, bool on)
        {
            if (A.Look) return;
            if (name.StartsWith("HD pack x", StringComparison.Ordinal)) { TexPack("m.hd", null, "remove", "--hd"); return; }
            A.HdPack.Stop();
            try { Directory.Delete(Path.Combine(Textures(on ? "replace" : "off"), name), true); } catch (Exception e) { A.Say(e.Message); }
            Changed();
        }
        // texpack.ps1 with these words. after: once it has ended, with whether it worked.
        public void TexPack(string title, Action<bool> after, params string[] args)
        {
            if (!A.Free()) return;
            var j = new HelperJob { TitleKey = title, StartKey = "st.working", Script = A.Script("texpack.ps1"), Log = "texpack" };
            j.Args.AddRange(args);
            j.Explain = TexWhy;
            j.Ended = delegate (bool ok) { Changed(); if (after != null) after(ok); };
            Start(j);
        }
        static string TexWhy(string l, bool worked)
        {
            if (worked) return null;
            if (l.StartsWith("No saved textures") || l.StartsWith("No saved car or track textures")) return "hdp.f.nodump";
            if (l.StartsWith("The saved textures don't say which car")) return "hdp.f.nocars";
            if (l.StartsWith("This livery has no pictures")) return "hdp.f.nopics";
            if (l.StartsWith("A livery named")) return "hdp.f.livthere";
            if (l.StartsWith("This zip has no livery")) return "hdp.f.notlivery";
            if (l.StartsWith("This zip has no theme.json")) return "hdp.f.nottheme";
            if (l.StartsWith("A theme named")) return "hdp.f.themethere";
            if (l.StartsWith("Nothing in it this port uses")) return "hdp.f.themeempty";
            if (l.Contains("doesn't hold Real-ESRGAN")) return "hdp.esr.notit";
            return null;
        }
        public List<string> Themes() { return Folders(Path.Combine(P.Gt5, "themes"), "theme.json"); }
        // The music folders a theme can have, and the game's setting for each (gt5_music.cpp).
        static readonly string[] Places = { "menu", "race", "slideshow", "prerace", "postrace", "finish", "dealer", "usedcar", "tuning", "gtauto", "reward" };
        static string MusicKey(string place) { return "GT5_MUSIC_" + place.ToUpperInvariant() + "_DIR"; }
        void AddTheme(string zip)
        {
            var before = Themes();
            TexPack("m.theme", delegate (bool ok)
            {
                if (!ok) return;
                // Its music plays from now on: that is what it was installed for.
                foreach (string t in Themes())
                {
                    if (before.Contains(t)) continue;
                    bool any = false;
                    foreach (string s in Places)
                    {
                        string m = Path.Combine(P.Gt5, "themes", t, "music", s);
                        try { if (Directory.Exists(m) && Directory.GetFiles(m).Length > 0) { S.Set(MusicKey(s), m); any = true; } } catch { }
                    }
                    if (any) { S.Set("GT5_MUSIC", "1"); A.Save(); }
                }
            }, "theme-install", zip);
        }
        public void RemoveTheme(string name)
        {
            string dir = Path.Combine(P.Gt5, "themes", name);
            TexPack("m.theme", delegate (bool ok)
            {
                if (!ok) return;
                foreach (string s in Places) if (S.Get(MusicKey(s)).StartsWith(dir + "\\", StringComparison.OrdinalIgnoreCase)) S.Set(MusicKey(s), "");
                A.Save();
            }, "theme-remove", "--name", name);
        }
        public List<string> Liveries() { return Folders(Path.Combine(P.Gt5, "liveries"), null); }
        // GT5\deps\esrgan: fetched there, or path.txt naming the player's own copy.
        public bool Esrgan
        {
            get
            {
                try
                {
                    string dir = Path.Combine(P.Gt5, "deps", "esrgan"), exe = Path.Combine(dir, "realesrgan-ncnn-vulkan.exe"), own = Path.Combine(dir, "path.txt");
                    if (!File.Exists(exe) && File.Exists(own)) exe = Path.Combine(File.ReadAllText(own).Trim(), "realesrgan-ncnn-vulkan.exe");
                    return File.Exists(exe) && File.Exists(Path.Combine(Path.GetDirectoryName(exe), "models", "realesrgan-x4plus.bin"));
                }
                catch { return false; }
            }
        }

        // -- the shared mods' list: mods-index.json of the published repository -------------------------------------------------
        // https only; a zip is no larger than the list says and has the SHA-256 the list gives. GT5_LAUNCHER_MODS_INDEX (tests): another
        // address, or a file.
        const string IndexUrl = "https://raw.githubusercontent.com/MormonFTP-hub/gt5-recomp/main/mods-index.json";
        const long MaxZip = 64L << 20;
        public List<Dictionary<string, object>> Index = new List<Dictionary<string, object>>();
        public string IndexError = ""; public bool Asking; bool indexAsked;
        public void AskIndex()
        {
            if (indexAsked) return;
            string src = Environment.GetEnvironmentVariable("GT5_LAUNCHER_MODS_INDEX");
            if (!string.IsNullOrEmpty(src) && !Https(src)) { indexAsked = true; try { TakeIndex(File.ReadAllText(src, Encoding.UTF8)); } catch (Exception e) { IndexError = e.Message; } return; }
            if (A.Look) return;
            if (string.IsNullOrEmpty(src)) src = IndexUrl;
            indexAsked = Asking = true; var ui = SynchronizationContext.Current;
            ThreadPool.QueueUserWorkItem(delegate
            {
                string json = null, err = "";
                try
                {
                    ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
                    using (var wc = new WebClient()) { wc.Headers[HttpRequestHeader.UserAgent] = "GT5-Launcher"; wc.Encoding = Encoding.UTF8; json = wc.DownloadString(src); }
                }
                catch (Exception e) { err = e.Message; }
                if (ui != null) ui.Post(delegate { Asking = false; IndexError = err; if (err != "") indexAsked = false; else TakeIndex(json); Changed(); }, null);
            });
        }
        void TakeIndex(string json)
        {
            Index.Clear();
            Dictionary<string, object> d = null;
            try { d = new JavaScriptSerializer { MaxJsonLength = 8 << 20 }.Deserialize<Dictionary<string, object>>(json); } catch { }
            if (ModTools.Str(d, "format") != "1") { IndexError = "mods-index.json"; return; }
            foreach (var e in ModTools.Rows(d, "mods"))
            {
                if (Index.Count >= 500) break;
                var eb = Words(e, "eboots");        // for another copy of the game: not for here
                if (eb.Count > 0 && !eb.Contains("*") && eboot != "" && !eb.Exists(delegate (string s) { return s.Equals(eboot, StringComparison.OrdinalIgnoreCase); })) continue;
                if (Of(e, "name", 48) != "" && Https(Of(e, "zip", 400))) Index.Add(e);
            }
        }
        public static string Of(Dictionary<string, object> d, string k, int n) { return Short(ModTools.Str(d, k), n); }
        static List<string> Words(Dictionary<string, object> d, string k)
        {
            var l = new List<string>(); object o;
            if (d.TryGetValue(k, out o) && o is System.Collections.IEnumerable && !(o is string)) foreach (object x in (System.Collections.IEnumerable)o) if (x != null && l.Count < 20) l.Add(Convert.ToString(x, CultureInfo.InvariantCulture));
            return l;
        }
        public static bool Https(string url) { Uri u; return Uri.TryCreate(url, UriKind.Absolute, out u) && u.Scheme == Uri.UriSchemeHttps; }

        // GT5\mods\.from-list.json: {name: {folder, sha256, version, zip, when}} of the mods that came from the list.
        string ListedFile { get { return Path.Combine(P.Mods, ".from-list.json"); } }
        Dictionary<string, Dictionary<string, object>> Listed()
        {
            var d = new Dictionary<string, Dictionary<string, object>>(StringComparer.OrdinalIgnoreCase);
            try
            {
                if (File.Exists(ListedFile))
                    foreach (var kv in new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(File.ReadAllText(ListedFile, Encoding.UTF8))) { var e = kv.Value as Dictionary<string, object>; if (e != null) d[kv.Key] = e; }
            }
            catch { }
            return d;
        }
        void WriteListed(Dictionary<string, Dictionary<string, object>> all)
        {
            try { Directory.CreateDirectory(P.Mods); File.WriteAllText(ListedFile, new JavaScriptSerializer().Serialize(all), new UTF8Encoding(false)); } catch { }
        }
        // The list's mod here, null when it isn't. newer: the list has another copy (another zip than the one it came from; for one that
        // came some other way, another version).
        public ModHere Here(Dictionary<string, object> e, out bool newer)
        {
            newer = false; string name = Of(e, "name", 48);
            foreach (var m in Read())
            {
                string own = name;
                try { own = ModTools.Str(new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(File.ReadAllText(Path.Combine(m.Dir, "mod.json"))), "name"); } catch { }
                if (own == "") own = m.Folder;
                if (!own.Equals(name, StringComparison.OrdinalIgnoreCase)) continue;
                var h = new ModHere { Name = own, Folder = m.Folder, Version = m.Version, Code = m.Code };
                Dictionary<string, object> from;
                if (Listed().TryGetValue(name, out from) && ModTools.Str(from, "folder").Equals(h.Folder, StringComparison.OrdinalIgnoreCase)) h.Sha = ModTools.Str(from, "sha256").ToLowerInvariant();
                string sha = ModTools.Str(e, "sha256").ToLowerInvariant(), ver = Of(e, "version", 20);
                newer = h.Sha != "" ? h.Sha != sha : ver != "" && ver != h.Version;
                return h;
            }
            return null;
        }
        public string Getting = "";                  // the name of the one that is coming
        public void Get(Dictionary<string, object> e)
        {
            if (A.Look || Getting != "" || !Ready(ModTools.Tool(P))) return;
            string url = Of(e, "zip", 400), name = Of(e, "name", 48), want = ModTools.Str(e, "sha256").ToLowerInvariant(), ver = Of(e, "version", 20);
            long size; if (!long.TryParse(ModTools.Str(e, "size"), NumberStyles.None, CultureInfo.InvariantCulture, out size)) size = 0;
            if (!Regex.IsMatch(name, "^[a-z0-9][a-z0-9-]{0,47}$") || !Regex.IsMatch(want, "^[0-9a-f]{64}$") || size <= 0 || size > MaxZip) { A.Say(T.Get("mb.bad")); return; }
            bool newer; var h = Here(e, out newer);
            // One of that name in a folder of another name came some other way: a second copy would come beside it.
            if (h != null && !h.Folder.Equals(name, StringComparison.OrdinalIgnoreCase)) { A.Say(string.Format(T.Get("mb.there"), name)); return; }
            if (h != null && A.Game.Up) { A.Say(T.Get("fail.game")); return; }
            Getting = name; Changed();
            string dir = Path.Combine(P.Root ?? P.Gt5, "downloads", "mods"), file = Path.Combine(dir, name + ".zip");
            var ui = SynchronizationContext.Current;
            ThreadPool.QueueUserWorkItem(delegate
            {
                string err = Download(url, dir, file, size, want);
                if (ui == null) return;
                ui.Post(delegate
                {
                    if (err != null) { Getting = ""; Changed(); A.Say(err); return; }
                    Install(file, h != null, want, delegate (string line)
                    {
                        Getting = "";
                        if (line != null) { Changed(); return; }
                        var all = Listed();
                        all[name] = new Dictionary<string, object> { { "folder", name }, { "sha256", want }, { "version", ver }, { "zip", url }, { "when", DateTime.UtcNow.ToString("yyyy-MM-dd", CultureInfo.InvariantCulture) } };
                        WriteListed(all);
                    });
                }, null);
            });
        }
        // null when the file is there and is the one the list names.
        static string Download(string url, string dir, string file, long size, string want)
        {
            string part = file + ".part";
            try
            {
                Directory.CreateDirectory(dir);
                ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
                var rq = (HttpWebRequest)WebRequest.Create(url);
                rq.UserAgent = "GT5-Launcher"; rq.Timeout = 30000; rq.ReadWriteTimeout = 30000;
                bool bad = false;
                using (var rs = (HttpWebResponse)rq.GetResponse())
                {
                    if (rs.ResponseUri.Scheme != Uri.UriSchemeHttps || rs.ContentLength > size) return T.Get("mb.bad");
                    using (var input = rs.GetResponseStream()) using (var output = File.Create(part)) using (var sha = SHA256.Create())
                    {
                        var buf = new byte[65536]; long got = 0; int n;
                        while ((n = input.Read(buf, 0, buf.Length)) > 0)
                        {
                            got += n; if (got > size) { bad = true; break; }
                            output.Write(buf, 0, n); sha.TransformBlock(buf, 0, n, null, 0);
                        }
                        sha.TransformFinalBlock(buf, 0, 0);
                        if (got != size || BitConverter.ToString(sha.Hash).Replace("-", "").ToLowerInvariant() != want) bad = true;
                    }
                }
                if (bad) { File.Delete(part); return T.Get("mb.bad"); }
                if (File.Exists(file)) File.Delete(file);
                File.Move(part, file);
                return null;
            }
            catch (Exception ex) { try { File.Delete(part); } catch { } return ex.Message; }
        }

        // -- RPCS3's community patches for this copy of the game (rpcs3_mods.py; the list comes from rpcs3.net) ------------------
        public List<Dictionary<string, object>> PatchList = new List<Dictionary<string, object>>();
        public bool PatchAsking; bool patchAsked;
        // The list file is there (fetched when it is missing or older than a week); done: null, or why not.
        void Patches(Action<string> done)
        {
            string f = ModTools.PatchFile(P);
            if (File.Exists(f) && (DateTime.UtcNow - File.GetLastWriteTimeUtc(f)).TotalDays < 7) { done(null); return; }
            var ui = SynchronizationContext.Current;
            ThreadPool.QueueUserWorkItem(delegate { string err = ModTools.Download(P); if (ui != null) ui.Post(delegate { done(File.Exists(f) ? null : err); }, null); });
        }
        public void AskPatches()
        {
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_PATCHES_FILE");
            if (!string.IsNullOrEmpty(test)) { TakePatches(File.ReadAllText(test, Encoding.UTF8)); return; }
            if (A.Look || patchAsked || !ModTools.Ready(P, ModTools.Script(P))) return;
            patchAsked = PatchAsking = true;
            Patches(delegate (string err)
            {
                if (err != null) { patchAsked = PatchAsking = false; Changed(); return; }
                ReadPatches();
            });
        }
        void ReadPatches()
        {
            ModTools.Run(null, P, new List<string> { ModTools.Script(P), ModTools.PatchFile(P), "--json" }, delegate (int code, string o, string e) { PatchAsking = false; if (code == 0) TakePatches(o); Changed(); });
        }
        void TakePatches(string json)
        {
            PatchList.Clear();
            try { foreach (var r in ModTools.Rows(new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.Deserialize<Dictionary<string, object>>(json), "patches")) if (ModTools.True(r, "fits")) PatchList.Add(r); } catch { }
        }
        public void AddPatch(Dictionary<string, object> r)
        {
            if (A.Look || Getting != "") return;
            Getting = ModTools.Str(r, "name"); Changed();
            ModTools.Run(null, P, ModTools.AddArgs(P, Getting, null), delegate (int code, string o, string e)
            {
                Getting = "";
                if (code != 0) { Changed(); A.Say(ModTools.LastLine(o, e)); return; }
                r["added"] = true; Now(); Ask();
                int n; if (int.TryParse(ModTools.Str(r, "code"), out n) && n > 0) Build();
            });
        }
        // One of the patches is in GT5\mods.
        public bool PatchHere(Dictionary<string, object> r)
        {
            string dir = ModTools.Str(r, "mod");
            return dir == "" ? ModTools.True(r, "added") : List().Exists(delegate (ModInfo m) { return m.Folder.Equals(dir, StringComparison.OrdinalIgnoreCase); });
        }
    }

    // Windows' own windows for choosing a file or a folder.
    static class Files2
    {
        public static string[] Open(string filter, bool many, string at = null)
        {
            if (Outside.Test != null) { string x = Outside.Test("open", filter); return x == null ? null : x.Split('|'); }
            var d = new Microsoft.Win32.OpenFileDialog { Filter = filter, Multiselect = many }; if (at != null) d.InitialDirectory = at;
            return d.ShowDialog(System.Windows.Application.Current == null ? null : System.Windows.Application.Current.MainWindow) == true ? d.FileNames : null;
        }
        public static string One(string filter, string at = null) { var f = Open(filter, false, at); return f == null || f.Length == 0 ? null : f[0]; }
        public static string Save(string filter, string name)
        {
            foreach (char c in Path.GetInvalidFileNameChars()) name = name.Replace(c, '_');
            if (Outside.Test != null) return Outside.Test("save", name);
            var d = new Microsoft.Win32.SaveFileDialog { Filter = filter, FileName = name, OverwritePrompt = true };
            return d.ShowDialog(System.Windows.Application.Current == null ? null : System.Windows.Application.Current.MainWindow) == true ? d.FileName : null;
        }
        public static string Folder(string at)
        {
            if (Outside.Test != null) return Outside.Test("folder", at);
            OldWindows.Begin();
            try
            {
                using (var d = new System.Windows.Forms.FolderBrowserDialog { ShowNewFolderButton = true, SelectedPath = Directory.Exists(at) ? at : "" })
                    return d.ShowDialog() == System.Windows.Forms.DialogResult.OK && d.SelectedPath != "" ? d.SelectedPath : null;
            }
            finally { OldWindows.End(); }
        }
        public static void Show(string file) { Outside.Show(file); }
    }
}
