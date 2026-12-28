// PS3_KEYS: which key does what.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Diagnostics.Eventing.Reader;
using System.Globalization;
using System.IO;
using System.Net;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Web.Script.Serialization;

namespace Gt5Launcher
{
    // ---- Keyboard keys: PS3_KEYS, as the game reads it (ps3recomp libs\input\cellPad.c, kb_init) -------
    // "button:key[/key...]" pairs split by commas. A bound button takes only its keys; the others keep
    // their default key unless a binding took it. The launcher writes only the buttons that differ from
    // the defaults, so with nothing changed PS3_KEYS stays empty and the game keeps its old keys.
    static class KeyBinds
    {
        public static readonly string[] Order = { "cross", "square", "r2", "l2", "circle", "triangle", "l1", "r1", "l3", "r3",
            "select", "start", "up", "down", "left", "right",
            "lstick_up", "lstick_down", "lstick_left", "lstick_right", "rstick_up", "rstick_down", "rstick_left", "rstick_right",
            "wheel_plus", "wheel_minus", "wheel_dial_right", "wheel_dial_left", "wheel_enter" };   // [rtakeys] no key by default
        static readonly Dictionary<string, string> Def = new Dictionary<string, string>
        {
            { "up", "Up" }, { "down", "Down" }, { "left", "Left" }, { "right", "Right" }, { "cross", "Z" }, { "circle", "X" },
            { "square", "A" }, { "triangle", "S" }, { "l1", "Q" }, { "r1", "W" }, { "l2", "1" }, { "r2", "2" },
            { "start", "Enter" }, { "select", "Tab" },
        };
        // Windows virtual-key code -> the name the game takes. Letters, digits, F-keys and Num0-9 are made below.
        static readonly Dictionary<int, string> Vk = new Dictionary<int, string>
        {
            { 0x20, "Space" }, { 0x0D, "Enter" }, { 0x09, "Tab" }, { 0x08, "Backspace" }, { 0x26, "Up" }, { 0x28, "Down" },
            { 0x25, "Left" }, { 0x27, "Right" }, { 0x2D, "Insert" }, { 0x2E, "Delete" }, { 0x24, "Home" }, { 0x23, "End" },
            { 0x21, "PageUp" }, { 0x22, "PageDown" }, { 0x14, "CapsLock" }, { 0x6B, "NumPlus" }, { 0x6D, "NumMinus" },
            { 0x6A, "NumMultiply" }, { 0x6F, "NumDivide" }, { 0x6E, "NumDecimal" }, { 0xBC, "Comma" }, { 0xBE, "Period" },
            { 0xBF, "Slash" }, { 0xBA, "Semicolon" }, { 0xDE, "Apostrophe" }, { 0xDB, "LBracket" }, { 0xDD, "RBracket" },
            { 0xDC, "Backslash" }, { 0xBD, "Minus" }, { 0xBB, "Equals" }, { 0xC0, "Grave" }, { 0xE2, "IntlBackslash" },
            { 0xA0, "LShift" }, { 0xA1, "RShift" }, { 0xA2, "LCtrl" }, { 0xA3, "RCtrl" }, { 0xA4, "LAlt" }, { 0xA5, "RAlt" },
            { 0x05, "Mouse4" }, { 0x06, "Mouse5" },
        };
        static readonly List<string> Known = MakeKnown();
        static List<string> MakeKnown()
        {
            var l = new List<string>(Vk.Values);
            for (char c = 'A'; c <= 'Z'; c++) l.Add(c.ToString());
            for (char c = '0'; c <= '9'; c++) { l.Add(c.ToString()); l.Add("Num" + c); }
            for (int i = 1; i <= 24; i++) l.Add("F" + i);
            l.Add("Shift"); l.Add("Ctrl"); l.Add("Alt");
            return l;
        }

        // A key name in the game's spelling, or null for one it doesn't know (and Esc, the quit key).
        public static string Canon(string name)
        {
            foreach (var k in Known) if (string.Equals(k, name, StringComparison.OrdinalIgnoreCase)) return k;
            return null;
        }

        // The name of a key pressed in the launcher (a WM_KEYDOWN/WM_SYSKEYDOWN), or null.
        public static string FromKey(int vk, long lParam)
        {
            bool ext = (lParam & 0x01000000) != 0;
            int scan = (int)((lParam >> 16) & 0xFF);
            if (vk == 0x10) vk = scan == 0x36 ? 0xA1 : 0xA0;   // Shift: the right one has its own scan code
            if (vk == 0x11) vk = ext ? 0xA3 : 0xA2;
            if (vk == 0x12) vk = ext ? 0xA5 : 0xA4;
            if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return ((char)vk).ToString();
            if (vk >= 0x70 && vk <= 0x87) return "F" + (vk - 0x6F);
            if (vk >= 0x60 && vk <= 0x69) return "Num" + (vk - 0x60);
            string n;
            return Vk.TryGetValue(vk, out n) ? n : null;
        }

        public static string Pretty(string k)
        {
            switch (k)
            {
                case "Left": return "\u2190";      // as they stand on the keys: the same in every language
                case "Up": return "\u2191";
                case "Right": return "\u2192";
                case "Down": return "\u2193";
                case "LAlt": return "L Alt";
                case "RAlt": return "R Alt";
                case "LCtrl": return "L Ctrl";
                case "RCtrl": return "R Ctrl";
                case "LShift": return "L Shift";
                case "RShift": return "R Shift";
                default: return k;
            }
        }

        public static List<string> Default(string b)
        {
            var l = new List<string>();
            string k;
            if (Def.TryGetValue(b, out k)) l.Add(k);
            return l;
        }

        public static Dictionary<string, List<string>> Defaults()
        {
            var m = new Dictionary<string, List<string>>();
            foreach (var b in Order) m[b] = Default(b);
            return m;
        }

        public static Dictionary<string, List<string>> Parse(string s)
        {
            var map = Defaults();
            var bound = new Dictionary<string, List<string>>();
            foreach (var item in (s ?? "").Split(','))
            {
                int c = item.IndexOf(':');
                if (c < 0) continue;
                string b = item.Substring(0, c).Trim().ToLowerInvariant();
                if (Array.IndexOf(Order, b) < 0) continue;
                if (!bound.ContainsKey(b)) bound[b] = new List<string>();
                foreach (var part in item.Substring(c + 1).Split('/'))
                {
                    string k = Canon(part.Trim());
                    if (k != null && !bound[b].Contains(k) && bound[b].Count < 4) bound[b].Add(k);
                }
            }
            foreach (var kv in bound) map[kv.Key] = kv.Value;
            foreach (var b in Order)
            {
                if (bound.ContainsKey(b)) continue;
                foreach (var kv in bound) foreach (var k in kv.Value) map[b].Remove(k);
            }
            return map;
        }

        public static string Format(Dictionary<string, List<string>> map)
        {
            var parts = new List<string>();
            foreach (var b in Order)
            {
                var cur = map[b];
                var def = Default(b);
                bool same = cur.Count == def.Count;
                for (int i = 0; same && i < cur.Count; i++) same = cur[i] == def[i];
                if (!same) parts.Add(b + ":" + (cur.Count == 0 ? "none" : string.Join("/", cur.ToArray())));
            }
            return string.Join(",", parts.ToArray());
        }
    }

    // The keys as the player's settings have them, and what a key pressed for one of them changes. A key stands in one place only: taken for one,
    // it leaves the other. Without a window.
    class KeySet
    {
        // The port's own keys (gt5_menu.cpp, refresh_settings, has their rules): the setting, its name, the key when nothing is set ("": none).
        // "none" takes the key away. The settings' own key can't be taken away.
        public static readonly string[][] Own =
        {
            new[] { "GT5_MENU_KEY", "pk.menu", "F1" }, new[] { "GT5_FREECAM_KEY", "pk.freecam", "F6" }, new[] { "GT5_HUD_KEY", "pk.hud", "F7" }, new[] { "GT5_SHOT_KEY", "pk.shot", "F8" },
            new[] { "GT5_RADAR_KEY", "pk.radar", "" }, new[] { "GT5_SPOTTER_KEY", "pk.spot", "" }, new[] { "GT5_AUTOPILOT_KEY", "pk.auto", "" }, new[] { "GT5_MUSIC_NEXT_KEY", "pk.next", "F5" }, new[] { "GT5_MUSIC_PREV_KEY", "pk.prev", "" },
        };
        readonly Settings S;
        readonly Action save;
        Dictionary<string, List<string>> map;
        public KeySet(Settings s, Action save) { S = s; this.save = save; Read(); }
        public void Read() { map = KeyBinds.Parse(S.Get("PS3_KEYS")); }
        static string[] OwnRow(string id) { foreach (var k in Own) if (k[0] == id) return k; return null; }

        string Key(string[] row)
        {
            string v = S.Get(row[0]).Trim();
            if (v == "") return row[2];
            if (v == "0" || string.Equals(v, "none", StringComparison.OrdinalIgnoreCase)) return "";
            return KeyBinds.Canon(v) ?? row[2];   // a name the game doesn't know: its default, as there
        }
        static string Nothing(string[] row) { return row[2] == "" ? "" : "none"; }

        // The keys of one button or function, by the names a player reads.
        public List<string> Of(string id)
        {
            var l = new List<string>(); var row = OwnRow(id);
            if (row == null) { foreach (string k in map[id]) l.Add(KeyBinds.Pretty(k)); return l; }
            string own = Key(row), next = Key(OwnRow("GT5_MUSIC_NEXT_KEY"));
            if (own != "") l.Add(KeyBinds.Pretty(own));
            else if (id == "GT5_MUSIC_PREV_KEY" && next != "") l.Add("Shift + " + KeyBinds.Pretty(next));
            return l;
        }
        public bool Takes(string id) { return OwnRow(id) == null; }                 // several keys, and a mouse button
        public bool Full(string id) { return OwnRow(id) != null || map[id].Count >= 4; }
        public bool Changed(string id)
        {
            var row = OwnRow(id);
            if (row != null) return Key(row) != row[2];
            return !Same(map[id], KeyBinds.Default(id));
        }
        static bool Same(List<string> a, List<string> b) { if (a.Count != b.Count) return false; for (int i = 0; i < a.Count; i++) if (a[i] != b[i]) return false; return true; }

        // The key k for id; add: next to the ones there. False: that key can't be used there.
        public bool Take(string id, string k, bool add)
        {
            var row = OwnRow(id);
            if (row != null)
            {
                // Not the mouse, Shift, Ctrl and Alt (held with other keys), F11 (full screen) and the settings' own key.
                if (k == "F11" || k.StartsWith("Mouse") || k.EndsWith("Shift") || k.EndsWith("Ctrl") || k.EndsWith("Alt")) return false;
                if (id != "GT5_MENU_KEY" && Key(Own[0]) == k) return false;
                foreach (var o in Own) if (o != row && Key(o) == k) S.Set(o[0], Nothing(o));
                foreach (var kv in map) kv.Value.Remove(k);
                S.Set(id, k == row[2] ? "" : k);
            }
            else
            {
                if (Key(Own[0]) == k) return false;
                foreach (var o in Own) if (Key(o) == k) S.Set(o[0], Nothing(o));
                foreach (var kv in map) if (kv.Key != id) kv.Value.Remove(k);
                if (!add) map[id].Clear();
                if (!map[id].Contains(k) && map[id].Count < 4) map[id].Add(k);
            }
            Write();
            return true;
        }
        public bool CanClear(string id) { return id != "GT5_MENU_KEY" && Of(id).Count > 0 && !(OwnRow(id) != null && Key(OwnRow(id)) == ""); }
        public void Clear(string id)
        {
            var row = OwnRow(id);
            if (row != null) S.Set(id, Nothing(row)); else map[id].Clear();
            Write();
        }
        // The key it comes with, which leaves the place it has now.
        public void Default(string id)
        {
            var row = OwnRow(id);
            if (row != null) { if (row[2] == "") S.Set(id, ""); else { Take(id, row[2], false); return; } }
            else { map[id].Clear(); foreach (string k in KeyBinds.Default(id)) Take(id, k, true); }
            Write();
        }
        public bool AnyChanged { get { foreach (var o in Own) if (Changed(o[0])) return true; foreach (var kv in map) if (Changed(kv.Key)) return true; return false; } }
        public void Reset() { map = KeyBinds.Defaults(); foreach (var o in Own) S.Set(o[0], ""); Write(); }
        void Write() { S.Set("PS3_KEYS", KeyBinds.Format(map)); save(); }
    }
}
