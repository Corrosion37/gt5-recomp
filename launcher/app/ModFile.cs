// A mod.json the launcher's own windows write (car stats, engine swaps, event changes). Whatever else is in the file, written by hand, stays.
using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;

namespace Gt5Launcher
{
    class ModFile
    {
        readonly Hub A; readonly string dir, file, name, part; readonly bool goes;
        public Dictionary<string, object> Top = new Dictionary<string, object>();
        // part: "cars" or "events". goes: without anything in it the file goes too.
        public ModFile(Hub a, string name, string part, bool goes)
        {
            A = a; this.name = name; this.part = part; this.goes = goes; dir = Path.Combine(a.P.Mods, name); file = Path.Combine(dir, "mod.json");
            if (!File.Exists(file)) return;
            try { Top = Read(File.ReadAllText(file)); } catch { Top = null; }
            if (Top == null) { Bad = true; Top = new Dictionary<string, object>(); }
        }
        // The file is there and can't be read (a comma too many in one written by hand): nothing here writes over it or deletes it.
        public readonly bool Bad;
        public static Dictionary<string, object> Read(string text) { return new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.Deserialize<Dictionary<string, object>>(text); }
        // What is left when nothing is changed any more: the head every mod.json has. Anything else in it is somebody's.
        public static bool Empty(Dictionary<string, object> d, string part)
        {
            foreach (var kv in d)
            {
                if (kv.Key == "name" || kv.Key == "description" || kv.Key == "default") continue;
                var c = kv.Value as IDictionary;
                if (kv.Key != part || c == null || c.Count > 0) return false;
            }
            return true;
        }
        public Dictionary<string, object> Part
        {
            get { object o; var d = Top.TryGetValue(part, out o) ? o as Dictionary<string, object> : null; if (d == null) { d = new Dictionary<string, object>(); Top[part] = d; } return d; }
        }
        // The fields of one car (or event file); an empty set when it has none.
        public Dictionary<string, object> Of(string key) { object o; return Part.TryGetValue(key, out o) && o is Dictionary<string, object> ? (Dictionary<string, object>)o : new Dictionary<string, object>(); }
        public bool Has(string key) { return Of(key).Count > 0; }
        public string Get(string key, string field) { object o; return Of(key).TryGetValue(field, out o) && o != null && !(o is IDictionary) && (o is string || !(o is IEnumerable)) ? Convert.ToString(o, CultureInfo.InvariantCulture) : ""; }
        // "": the field goes, and the car with its last one. value: as Change.Read gives it, or a name (text).
        public void Set(string key, string field, string value, bool text)
        {
            var d = Of(key);
            if (string.IsNullOrEmpty(value)) d.Remove(field); else d[field] = text ? value : Change.Lit(value);
            if (d.Count == 0) Part.Remove(key); else Part[key] = d;
        }
        public void Remove(string key) { Part.Remove(key); }

        // null when it is written, else why not.
        public string Save()
        {
            if (A.Look) return null;
            if (Bad) return T.Get("mods.in.f.badjson");
            try
            {
                if (goes && Empty(Top, part))
                {
                    if (File.Exists(file)) File.Delete(file);
                    if (Directory.Exists(dir) && Directory.GetFileSystemEntries(dir).Length == 0) Directory.Delete(dir);
                    A.Mods.Touch(); return null;
                }
                // A new one counts at once, whatever a mod of this name that is gone was set to.
                if (!File.Exists(file)) { A.S.V.Remove("GT5_MOD_" + name.Replace("-", "_").ToUpperInvariant()); A.Save(); }
                var d = new Dictionary<string, object> { { "name", name }, { "description", "Made in the launcher (Mods > Create)." }, { "default", true } };
                foreach (var kv in Top) if (kv.Key != "name" && (kv.Key != "description" || kv.Value is string && (string)kv.Value != "") && (kv.Key != part || Part.Count > 0)) d[kv.Key] = kv.Value;
                Directory.CreateDirectory(dir);
                Settings.WriteWhole(file, Json(d, 0) + "\n");
                A.Mods.Touch(); return null;
            }
            catch (Exception e) { return e.Message; }
        }

        // The file as one reads it: a line for each car.
        public static string Json(object o, int deep)
        {
            if (o == null) return "null";
            if (o is string) return Quote((string)o);
            if (o is bool) return (bool)o ? "true" : "false";
            var d = o as IDictionary;
            if (d != null)
            {
                var l = new List<string>();
                foreach (DictionaryEntry kv in d) l.Add(Quote(Convert.ToString(kv.Key, CultureInfo.InvariantCulture)) + ": " + Json(kv.Value, deep + 1));
                string pad = new string(' ', 2 * deep + 2);
                return l.Count == 0 ? "{}" : deep > 1 ? "{" + string.Join(", ", l.ToArray()) + "}" : "{\n" + pad + string.Join(",\n" + pad, l.ToArray()) + "\n" + new string(' ', 2 * deep) + "}";
            }
            var e = o as IEnumerable;
            if (e != null) { var l = new List<string>(); foreach (object x in e) l.Add(Json(x, 9)); return "[" + string.Join(", ", l.ToArray()) + "]"; }
            return Convert.ToString(o, CultureInfo.InvariantCulture);
        }
        static string Quote(string s)
        {
            var b = new StringBuilder("\"");
            foreach (char c in s) { if (c == '"' || c == '\\') b.Append('\\').Append(c); else if (c < ' ') b.Append("\\u").Append(((int)c).ToString("x4")); else b.Append(c); }
            return b.Append('"').ToString();
        }
    }

    // A change of a number as the game's mods have it: "900" sets, "x1.5" multiplies, "+20" and "-20" add.
    static class Change
    {
        static readonly Regex Ok = new Regex(@"^(x?\d+(\.\d+)?|[+-]\d+(\.\d+)?)$"), Percent = new Regex(@"^([+-]?)(\d+(?:\.\d+)?)%$");
        // What was typed, in that form; percent becomes a factor ("+10%" is x1.1). null: not one.
        public static string Read(string typed)
        {
            string s = (typed ?? "").Replace(" ", "").Replace(',', '.').ToLowerInvariant().Replace('*', 'x').Replace('\u00d7', 'x');
            var m = Percent.Match(s);
            if (m.Success)
            {
                decimal p = decimal.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture) / 100m;
                p = m.Groups[1].Value == "+" ? 1 + p : m.Groups[1].Value == "-" ? 1 - p : p;
                return p < 0 ? null : "x" + p.ToString("0.####", CultureInfo.InvariantCulture);
            }
            return s == "" || Ok.IsMatch(s) ? s : null;
        }
        // A plain number is a number in the file, the others are text.
        public static object Lit(string v)
        {
            decimal d; int i;
            if (int.TryParse(v, NumberStyles.None, CultureInfo.InvariantCulture, out i)) return i;
            return Regex.IsMatch(v, @"^\d+\.\d+$") && decimal.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out d) ? (object)d : v;
        }
    }
}
