// What update.ps1 says while it works, as one figure from 0 to 1 for the button's place on the Play page, and why it stopped when it did.
using System;
using System.Globalization;
using System.Text.RegularExpressions;

namespace Gt5Launcher
{
    class UpdateSteps
    {
        static readonly Regex Ninja = new Regex(@"^\[(\d+)/(\d+)\]"), Ports = new Regex(@"^Native SPU: \w+, (\d+) of (\d+) done$"),
                              Switch = new Regex(@"^Switching from (.+) to (.+)$"), Shaders = new Regex(@"^GT5_SHADERS (\d+) (\d+)$"),
                              Estimate = new Regex(@"^GT5_ESTIMATE (\d+) (\d+) (\d+) (\d+)$");
        double lo, hi = 0.05, expect = 20, within, shown;
        bool counted, relifted, making;
        DateTime from;
        double estLift, estBuild;
        string said = "", net;
        public int Big;                 // it stopped to ask: a long update, and how many minutes
        public bool AlreadyOn;          // there was nothing to do
        public bool NoTest { get { return said.Contains("there is no test build"); } }

        public UpdateSteps(DateTime now) { from = now; }
        void Step(double l, double h, double secs, DateTime now) { lo = Math.Max(l, shown); hi = Math.Max(h, lo); expect = secs; within = 0; counted = false; from = now; }
        static double Num(Match m, int i) { return double.Parse(m.Groups[i].Value, CultureInfo.InvariantCulture); }

        public void Line(string line, DateTime now)
        {
            string t = (line ?? "").Trim();
            net = NetKind(t) ?? net;
            Match m = Ninja.Match(t);
            if (m.Success)
            {
                double n = Num(m, 1), of = Num(m, 2);
                if (of <= 0 || t.Contains("Re-running CMake")) return;       // "[0/1]" there counts nothing of the build
                if (n >= of) { Step(0.97, 0.98, 15, now); return; }
                counted = true; within = Math.Max(within, n / of);
                return;
            }
            m = Ports.Match(t);
            if (m.Success) { counted = true; within = Math.Max(within, 0.1 * Num(m, 1) / Math.Max(1, Num(m, 2))); return; }
            m = Shaders.Match(t);
            if (m.Success)
            {
                if (!making) { making = true; Step(0.98, 0.999, 60, now); }
                counted = true; within = Math.Min(1, Num(m, 1) / Math.Max(1, Num(m, 2)));
                return;
            }
            m = Estimate.Match(t);
            if (m.Success) { estLift = Num(m, 2); estBuild = Num(m, 3); return; }
            if (t.StartsWith("GT5_BIG ")) { int.TryParse(t.Substring(8), out Big); return; }
            if (Switch.IsMatch(t) || t.StartsWith("Reinstalling ")) { Step(0.02, 0.08, 15, now); return; }
            if (t.StartsWith("Already on ")) { AlreadyOn = true; return; }
            if (t.StartsWith("Putting back the build")) { Step(0.1, 0.95, 8, now); return; }
            if (t.StartsWith("ps3recomp:")) { Step(0.08, 0.12, 40, now); return; }
            // Translating and building share the bar as their times do on this PC; without an estimate, about half each.
            double mid = estLift > 0 && estBuild > 0 ? 0.12 + 0.85 * Math.Min(0.8, Math.Max(0.2, estLift / (estLift + estBuild))) : 0.55;
            if (t.StartsWith("Re-lifting")) { relifted = true; Step(0.12, mid, estLift > 0 ? estLift : 600, now); return; }
            if (t.StartsWith("Building (only what changed)")) { Step(relifted ? mid : 0.12, 0.97, estBuild > 0 ? estBuild : 300, now); return; }
            if (t.StartsWith("The build stopped. ")) { counted = false; return; }     // again with fewer jobs, or once more without Vulkan
            if (t.StartsWith("update: ")) said = t.Substring(8).ToLowerInvariant();
        }

        // Never backwards. A step that doesn't count creeps towards its end by its usual time.
        public double Part(DateTime now)
        {
            double w = counted ? within : Math.Max(within, Math.Min(0.95, 1 - Math.Exp(-(now - from).TotalSeconds / Math.Max(1, expect))));
            shown = Math.Max(shown, lo + (hi - lo) * w);
            return Math.Min(0.999, shown);
        }

        // The text for how it ended (T.Get): the player's game open, no way to github.com, or anything else.
        public string Why()
        {
            if (said.Contains("close the game")) return "fail.game";
            if (said.Contains("couldn't reach") || said.Contains("couldn't clone")) return net == "cert" ? "up.cert" : net == "cut" ? "up.cut" : "up.net";
            return "up.stop";
        }
        // What git said when it couldn't fetch: "cert" when something on the way replaced GitHub's certificate (an antivirus that reads
        // encrypted connections, a company's network), "cut" when the connection ended in the middle, else null.
        public static string NetKind(string line)
        {
            string s = (line ?? "").ToLowerInvariant();
            if (s.Contains("ssl certificate problem") || s.Contains("sec_e_untrusted_root") || s.Contains("certificate verify failed") ||
                s.Contains("server certificate verification failed") || s.Contains("cert_e_untrustedroot")) return "cert";
            if (s.Contains("connection was reset") || s.Contains("connection reset by peer") || s.Contains("recv failure") || s.Contains("early eof") || s.Contains("unexpected disconnect")) return "cut";
            return null;
        }
    }
}
