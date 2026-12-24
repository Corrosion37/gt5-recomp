// LAN play: this PC races others on one network, in the Master Mod's LAN Battle. play.bat turns GT5_LAN, GT5_LAN_IP, GT5_LAN_PEERS and
// GT5_LAN_ID into the game's network settings; the game tells players apart by that id alone.
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace Gt5Launcher
{
    class Lan
    {
        readonly Hub A;
        Paths P { get { return A.P; } }
        Settings S { get { return A.S; } }
        public Lan(Hub a) { A = a; }

        public static bool Gone;                     // pictures: as if the Master Mod weren't there
        public bool Ready()
        {
            if (Gone) return false;
            try
            {
                string games = Path.Combine(P.Gt5, "hdd0", "game");
                if (!Directory.Exists(games)) return false;
                foreach (string g in Directory.GetDirectories(games))
                {
                    string f = Path.Combine(g, "USRDIR", "mod_installed.txt");
                    if (!File.Exists(f)) continue;
                    foreach (string l in File.ReadAllLines(f))
                        if (l.StartsWith("mod:") && l.IndexOf("Master_Mod_", StringComparison.OrdinalIgnoreCase) >= 0) return true;
                }
            }
            catch { }
            return false;
        }

        // This PC's networks: every adapter that is up, with its IPv4 addresses (not loopback, not the 169.254 ones
        // Windows gives itself when nothing answered). The screenshot pages show an example address instead of this PC's.
        public List<KeyValuePair<string, string>> Addresses()
        {
            var list = new List<KeyValuePair<string, string>>();
            if (A.Look) { list.Add(new KeyValuePair<string, string>("192.0.2.10", "Ethernet  192.0.2.10")); return list; }
            try
            {
                foreach (var ni in System.Net.NetworkInformation.NetworkInterface.GetAllNetworkInterfaces())
                {
                    if (ni.OperationalStatus != System.Net.NetworkInformation.OperationalStatus.Up) continue;
                    if (ni.NetworkInterfaceType == System.Net.NetworkInformation.NetworkInterfaceType.Loopback) continue;
                    foreach (var ua in ni.GetIPProperties().UnicastAddresses)
                    {
                        var a = ua.Address;
                        if (a.AddressFamily != System.Net.Sockets.AddressFamily.InterNetwork) continue;
                        byte[] b = a.GetAddressBytes();
                        if (b[0] == 127 || (b[0] == 169 && b[1] == 254)) continue;
                        list.Add(new KeyValuePair<string, string>(a.ToString(), ni.Name + "  " + a));
                    }
                }
            }
            catch { }
            return list;
        }

        // Before Play with LAN play on: an address when none is chosen yet (the first network), and the player's id on the
        // network (GT5_LAN_ID, play.bat's PS3_NP_ONLINE_ID): the name in the letters an id may have, made different for
        // each PC by the address's last number. Changes are saved by Play.
        public void Prepare()
        {
            if (S.Get("GT5_LAN") != "1") return;
            // The Master Mod removed (or the game at another version) since LAN play was turned on: off, as the page shows it.
            if (!Ready()) { S.Set("GT5_LAN", ""); return; }
            // No address yet, or the one chosen is gone (the router gave this PC another): the only network there is.
            string ip = S.Get("GT5_LAN_IP");
            var nets = new List<string>();
            foreach (var c in Addresses()) nets.Add(c.Key);
            if (!nets.Contains(ip) && (ip == "" || nets.Count == 1) && nets.Count > 0) { ip = nets[0]; S.Set("GT5_LAN_IP", ip); }
            if (ip == "") return;
            string last = ip.Substring(ip.LastIndexOf('.') + 1);
            int n;
            if (last.Length > 3 || !int.TryParse(last, out n)) last = "0";
            S.Set("GT5_LAN_ID", Id(S.Get("PS3_USER_NAME"), last));
        }

        // The id on the network: the player name in the letters an id may have, then "-" and a number that differs per
        // PC (the address's last number on a LAN, the player number in an online party), 16 characters at most.
        public static string Id(string userName, string num)
        {
            var sb = new StringBuilder();
            foreach (char ch in userName ?? "")
                if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_') sb.Append(ch);
            string name = sb.ToString();
            if (name.Length == 0 || !char.IsLetter(name[0])) name = "Player" + name;
            if (name.Length > 16 - 1 - num.Length) name = name.Substring(0, 16 - 1 - num.Length);
            return name + "-" + num;
        }
    }
}
