// What the launcher puts right in settings.bat by itself: the first start on this PC, choices of older launchers, and values this
// PC can't use.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Diagnostics.Eventing.Reader;
using System.Globalization;
using System.IO;
using System.Net;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Web.Script.Serialization;

namespace Gt5Launcher
{
    class Care
    {
        readonly Paths P; readonly Settings S; readonly GpuInfo Gpu;
        public Care(Paths p, Settings s, GpuInfo g) { P = p; S = s; Gpu = g; }
        bool VulkanBuilt() { return Game.VulkanBuilt(P); }

        public void Start(bool look)
        {
            Older();
            if (!look) First();
            Values(look);
        }

        // Choices older launchers left, changed once (GT5_LAUNCHER_REV says up to where).
        void Older()
        {
            // v0.1.20-v0.1.22 chose 30 fps by themselves for small CPUs and laptops; it rarely helps, so
            // those installs go back to every frame once (it can be chosen again on the Display page).
            if (S.Get("GT5_LAUNCHER_REV") == "")
            {
                if (!S.Fresh && S.Get("GT5_SPEED") == "30") S.Set("GT5_SPEED", "");
                // Saved again by those versions, the Speed lines became settings of their own (LD_WATCH=2,
                // which the launcher never offers), so 30 fps stayed on with Speed set back.
                if (!S.Fresh && S.Get("LD_WATCH") == "2") { S.Set("LD_WATCH", ""); S.V.Remove("LD_WATCH_PRIORITY"); }
                S.Set("GT5_LAUNCHER_REV", "23");
                if (!S.Fresh) { try { S.Save(); } catch { } }
            }
            // Up to v1.0.2 "High" shadows were kept as an empty value, which means "High or less" now. A settings.bat has that line only
            // where somebody has picked shadows, so there High stays High. (An empty Resolution is in every file: 1080p can't be told
            // from never chosen.)
            if (S.Get("GT5_LAUNCHER_REV") == "23")
            {
                if (!S.Fresh && S.V.ContainsKey("LD_SHADOWS") && S.Get("LD_SHADOWS") == "") S.Set("LD_SHADOWS", "high");
                S.Set("GT5_LAUNCHER_REV", "24");
                if (!S.Fresh) { try { S.Save(); } catch { } }
            }
            // An empty Resolution was 1080 lines and stood in every older file, chosen or not. It is the screen's own size now, as on a new
            // install (the game draws as many lines as this PC has time for).
            if (S.Get("GT5_LAUNCHER_REV") == "24")
            {
                if (S.Get("LD_RES_TARGET") == "") S.Set("LD_RES_TARGET", "auto");
                S.Set("GT5_LAUNCHER_REV", "25");
                if (!S.Fresh) { try { S.Save(); } catch { } }
            }
            // No anti-aliasing was an empty value up to v1.0.3 and is a word now (nothing set is SMAA): what was off stays off. Before Values,
            // which empties DLSS's modes on a card without them: that isn't an "off".
            if (S.Get("GT5_LAUNCHER_REV") == "25")
            {
                if (!S.Fresh && S.Get("LD_AA").Trim() == "") S.Set("LD_AA", "off");
                S.Set("GT5_LAUNCHER_REV", "26");
                if (!S.Fresh) { try { S.Save(); } catch { } }
            }
            // Menus and B-Spec races at 30 fps have no row since v1.1.0, so nobody could switch them off again. Set by hand in settings.bat
            // after this they stay.
            if (S.Get("GT5_LAUNCHER_REV") == "26")
            {
                foreach (string key in new[] { "GT5_MENU_FPS", "GT5_BSPEC_LIGHT" }) if (S.Get(key) != "") S.Set(key, "");
                S.Set("GT5_LAUNCHER_REV", "27");
                if (!S.Fresh) { try { S.Save(); } catch { } }
            }
        }

        // The launcher's first start on a new install. Nothing set is the best picture for the card (the game's own rule); written is only where
        // Automatic resolution starts, and on the weakest PCs fewer things to draw. An install that has a settings.bat keeps what it has.
        void First()
        {
            if (!S.Fresh)
            {
                if ((S.Get("LD_RES_TARGET") == "auto" || S.Get("LD_RES_TARGET") == "") && S.Get("LD_RES_FIRST") == "")
                    try { S.Set("LD_RES_FIRST", TuneRules.FirstLines(TuneProbe.Read(S.Get("PS3_MONITOR"))).ToString(CultureInfo.InvariantCulture)); } catch { }
                return;
            }
            try
            {
                TunePc pc = TuneProbe.Read(S.Get("PS3_MONITOR"));
                var said = new List<string>();
                foreach (var kv in TuneRules.First(pc))
                {
                    if (kv.Key == "GT5_DETAIL")         // the lightest step of Quality
                    {
                        foreach (var r in SettingsTable.Rows) if (r.Source == "quality") foreach (string set in r.Choices[0].Sets) { int i = set.IndexOf('='); S.Set(set.Substring(0, i), set.Substring(i + 1)); }
                        said.Add("quality=low"); continue;
                    }
                    S.Set(kv.Key, kv.Value);
                    said.Add(kv.Key + "=" + kv.Value);
                }
                ProblemReport.Log(P, "first start: screen " + pc.ScreenW + " x " + pc.ScreenH + ", " + pc.Gpu + " (" + pc.VramMb + " MB, index " + TuneRules.CardIndex(pc) +
                                     "), " + pc.Cpu + " (tier " + TuneRules.CpuTier(pc) + "): " + string.Join(" ", said.ToArray()));
            }
            catch { }
        }

        // Values this launcher can't show as they are, put the way it writes them. At start and after each read.
        public void Values(bool look)
        {
            bool changed = false;
            // Settings this PC's graphics card can't use, from another PC or an older launcher: back to their default.
            // (DLSS's modes only: AMD's and Intel's run on any card.)
            if (!Gpu.Rtx && S.Get("LD_AA").StartsWith("dl", StringComparison.OrdinalIgnoreCase)) { S.Set("LD_AA", S.Get("LD_AA_PLAIN").Trim()); S.Set("LD_AA_PLAIN", ""); changed = true; }
            if (S.Get("LD_FG_METHOD") == "dlss" && !(Gpu.Rtx && Gpu.RtxFrameGen)) { S.Set("LD_FG_METHOD", ""); changed = true; }
            // The game's video mode (Display > Game's video mode, PS3_VIDEO_MODE): 1080p by default, 720p kept when it
            // is chosen. Until v0.1.214 a 720 here was turned back into 1080, so a hand-set 720 never reached the game
            // (#64); on a screen wider than 16:9 the 720p mode draws races at the full width, sharper across. Anything
            // else the game can't be offered becomes the default.
            { string vm = S.Get("PS3_VIDEO_MODE"); if (vm != "720" && vm != "1080") { S.Set("PS3_VIDEO_MODE", "1080"); changed = true; } }
            // Vulkan saved as the renderer but not in gt5.exe (an older launcher's choice, or a build that left it
            // out): DirectX 12, which is what play.bat starts then anyway.
            if (S.Get("GT5_RENDERER") == "vulkan" && !VulkanBuilt()) { S.Set("GT5_RENDERER", ""); changed = true; }
            if (NormalizeFrameGen()) changed = true;
            // Values older versions wrote that are called something else now.
            foreach (var o in SettingsTable.Old) if (S.Get(o[0]).Trim().Equals(o[1], StringComparison.OrdinalIgnoreCase)) { S.Set(o[0], o[2]); changed = true; }
            // The half-rate mod's tick (Game page, GT5_MOD_HALF_RATE) is Frame rate's 30 now: a tick that was on
            // becomes 30 where Frame rate was left unset, and the line goes either way.
            if (S.V.ContainsKey("GT5_MOD_HALF_RATE"))
            {
                if (S.Get("GT5_MOD_HALF_RATE") == "1" && S.Get("GT5_SPEED") == "") S.Set("GT5_SPEED", "30");
                S.V.Remove("GT5_MOD_HALF_RATE");
                changed = true;
            }
            // The laps of the Events window were in its mod; they are a setting of the Game page now.
            if (!look && EventChanges.MoveLaps(P, S)) changed = true;
            // Speed lines an older launcher left after the keys (its 30 fps): saved again without them.
            if (S.HasSpeedLines) changed = true;
            if (changed) { try { S.Save(); } catch { } }
        }

        // Frame generation as older versions wrote it (a multiplier alone meant "on", and LD_FRAMEGEN could name
        // the generator), put the way the game's menu writes it: LD_FRAMEGEN = 1 for on with a multiplier of 2 or
        // more, LD_FG_METHOD for the generator (empty = automatic). On stays on and off stays off. True: changed.
        bool NormalizeFrameGen()
        {
            string on = S.Get("LD_FRAMEGEN"), mult = S.Get("LD_FRAMEGEN_MULT"), how = S.Get("LD_FG_METHOD");
            bool multOn = mult == "2" || mult == "3" || mult == "4", changed = false;
            if (on != "" && on != "1" && on != "replay")   // "replay": only while a replay is on
            {
                if (how == "" && (on == "2" || on == "fsr" || on == "dlss")) S.Set("LD_FG_METHOD", on);
                S.Set("LD_FRAMEGEN", IsOn(on) || on == "2" || on == "fsr" || on == "dlss" ? "1" : ""); on = S.Get("LD_FRAMEGEN"); changed = true;
            }
            if (on == "" && multOn) { S.Set("LD_FRAMEGEN", "1"); on = "1"; changed = true; }
            if ((on == "1" || on == "replay") && !multOn) { S.Set("LD_FRAMEGEN_MULT", "2"); changed = true; }
            return changed;
        }

        static bool IsOn(string v)
        {
            v = (v ?? "").Trim().ToLowerInvariant();
            return v != "" && v != "0" && v != "off" && v != "no" && v != "false";
        }

    }
}
