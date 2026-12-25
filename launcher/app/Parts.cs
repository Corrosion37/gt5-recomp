// NVIDIA DLSS, AMD FSR and Intel XeSS: files the port doesn't carry. Picking a value that needs them gets them (GT5\\scripts\\add_dlss.ps1,
// add_fsr.ps1, add_xess.ps1).
using System;
using System.Collections.Generic;
using System.IO;
using System.Text.RegularExpressions;

namespace Gt5Launcher
{
    class Addon
    {
        public string Id, Title, Script, Log, WatchPath, CleanOnStop, Licence;
        public string[] Args, Files;             // Files: all there = here
        public bool Present() { foreach (var f in Files) if (!File.Exists(f)) return false; return true; }
    }

    class Parts
    {
        readonly Hub A;
        readonly List<Addon> all = new List<Addon>();
        public Parts(Hub a)
        {
            A = a;
            string build = Path.GetDirectoryName(A.P.Exe), deps = Path.Combine(A.P.Gt5, "deps");
            // add_dlss.ps1 -Accept: the player has accepted NVIDIA's licence (Get asks). GT5_DLSS_SDK=<folder>: a copy of the same SDK
            // release already on this PC, used instead of fetching.
            var args = new List<string> { "-Accept", "-NoPause" };
            string sdk = Environment.GetEnvironmentVariable("GT5_DLSS_SDK");
            if (!string.IsNullOrEmpty(sdk) && Directory.Exists(sdk)) { args.Add("-SdkDir"); args.Add(sdk); }
            all.Add(new Addon
            {
                Id = "dlss", Title = "j.dlss", Script = A.Script("add_dlss.ps1"), Args = args.ToArray(), Log = "add_dlss",
                Files = new[] { Path.Combine(build, "gt5_upscale_dlss.dll"), Path.Combine(build, "nvngx_dlss.dll") },
                WatchPath = Path.Combine(deps, "dlss", "DLSS", ".git"), CleanOnStop = Path.Combine(deps, "dlss"), Licence = DlssLicence(A.Script("add_dlss.ps1"))
            });
            all.Add(new Addon
            {
                Id = "fsr", Title = "j.fsr", Script = A.Script("add_fsr.ps1"), Args = new[] { "-NoPause" }, Log = "add_fsr",
                Files = new[] { Path.Combine(build, "gt5_upscale_fsr.dll"), Path.Combine(build, "amd_fidelityfx_loader_dx12.dll"), Path.Combine(build, "amd_fidelityfx_framegeneration_dx12.dll"),
                                Path.Combine(build, "amd_fidelityfx_upscaler_dx12.dll") },
                WatchPath = Path.Combine(deps, "fsr", "FidelityFX-SDK", ".git"), CleanOnStop = Path.Combine(deps, "fsr")
            });
            all.Add(new Addon
            {
                Id = "xess", Title = "j.xess", Script = A.Script("add_xess.ps1"), Args = new[] { "-NoPause" }, Log = "add_xess",
                Files = new[] { Path.Combine(build, "gt5_upscale_xess.dll"), Path.Combine(build, "libxess.dll") },
                WatchPath = Path.Combine(deps, "xess", "xess", ".git"), CleanOnStop = Path.Combine(deps, "xess")
            });
        }
        public Addon Of(string id) { return all.Find(delegate (Addon a) { return a.Id == id; }); }

        // What a value needs that isn't here yet; null: nothing.
        public Addon For(string key, string value)
        {
            string v = (value ?? "").ToLowerInvariant(), id = null;
            if (key == "LD_AA") id = v.StartsWith("dl") ? "dlss" : v.StartsWith("fsr") ? "fsr" : v.StartsWith("xess") ? "xess" : null;
            else if (key == "LD_FG_METHOD") id = v == "dlss" || v == "fsr" ? v : null;
            var a = id == null ? null : Of(id);
            return a == null || a.Present() ? null : a;
        }

        // The release add_dlss.ps1 fetches is pinned in the script itself ($Pin = @{ ... Tag = 'v310.9.16' ... }): the link names that one.
        static string DlssLicence(string script)
        {
            string tag = "v310.9.16";
            try
            {
                var m = Regex.Match(File.ReadAllText(script), @"\$Pin\s*=\s*@\{[^}]*?\bTag\s*=\s*'([^']+)'");
                if (m.Success) tag = m.Groups[1].Value;
            }
            catch { }
            return "https://github.com/NVIDIA/DLSS/blob/" + tag + "/LICENSE.txt";
        }

        public void Get(Addon a, Action ok, Action not)
        {
            if (A.Look) { ok(); return; }
            if (!A.Free()) { not(); return; }
            if (!File.Exists(A.P.Exe) || !File.Exists(a.Script)) { A.Say(T.Get("t.missing")); not(); return; }
            Action go = delegate
            {
                var j = new HelperJob { TitleKey = a.Title, Script = a.Script, DoneFiles = a.Files, Log = a.Log, WatchPath = a.WatchPath, CleanOnStop = a.CleanOnStop };
                j.Args.AddRange(a.Args);
                j.Ended = delegate (bool good) { if (good) ok(); else not(); };
                A.Run(j);
            };
            if (a.Licence == null) { go(); return; }
            A.Shell.Ask("NVIDIA DLSS", T.Get("dlss.licence"), T.Get("b.accept"), T.Get("b.cancel"), go, not, T.Get("b.licence"), delegate { Hub.Open(a.Licence); });
        }
    }
}
