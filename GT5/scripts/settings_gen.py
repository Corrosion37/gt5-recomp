"""settings_gen.py: makes every copy of the settings from the one list, GT5/config/settings.toml, and its texts,
GT5/config/settings_text.txt.

    python GT5/scripts/settings_gen.py [--runtime DIR]          write the files below
    python GT5/scripts/settings_gen.py --check [--runtime DIR]  change nothing; exit 1 when one isn't what the list makes

    share_docs/launcher/app/SettingsTable.cs           the launcher's rows
    GT5/src/menu/gt5_menu_list.h                       the F1 menu's rows
    share_docs/docs/SETTINGS.md                        its tables, between the two marks
    runtime/settings/gt5_settings_table.h              the game's list of keys (in the runtime's tree)

What the fields of the list mean stands at its top. Needs Python 3.11 or newer (tomllib)."""
import argparse, os, re, sys, tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
GT5 = os.path.dirname(HERE)
ROOT = os.path.dirname(GT5)
REGISTRY = os.path.join(GT5, "config", "settings.toml")
TEXTS = os.path.join(GT5, "config", "settings_text.txt")
MENU_LIST = os.path.join(GT5, "src", "menu", "gt5_menu_list.h")
DOC = os.path.join(ROOT, "share_docs", "docs", "SETTINGS.md")
LAUNCHER_TABLE = os.path.join(ROOT, "share_docs", "launcher", "app", "SettingsTable.cs")

LANGS = ("en", "zh", "es", "pt-br", "fr", "it", "de", "ru")
PAGES = ("graphics", "controls", "game")
PLACES = PAGES + ("all", "none")
KINDS = ("toggle", "choice", "number", "text", "action")
SOURCES = ("quality", "resolutions", "rates", "monitors", "languages", "controllers", "looks", "hud")
WORDS = ("dx12", "vulkan", "fg3", "fg4", "rtx", "fsr", "xess", "smaa", "hdr", "monitors2", "wide", "wheel", "sony", "xbox", "windows")
FIELDS = {"key", "id", "place", "group", "name", "kind", "apply", "default", "when", "only", "found", "source", "values", "on", "off",
          "min", "max", "step", "shown", "unit", "old", "note", "host", "launcher",
          "opens", "hint"}
RATES = ("30", "60", "120", "144", "165", "240", "display", "max")     # what GT5_SPEED takes (rsx_frame_rate.c)
KEY_RE = re.compile(r"^[A-Z][A-Z0-9]*_[A-Z0-9_]*[A-Z0-9]$")
# values that read the same everywhere: numbers with a unit, shapes, apertures, country codes
PLAIN = re.compile(r"^[-+]?\d[\d.:]*( ?(%|°|x|cm|m|h|min))?$|^f/\d|^[A-Z]{2}$")
ROWS_ON_A_PAGE = 9


class RegistryError(Exception):
    pass


def need(cond, msg):
    if not cond:
        raise RegistryError(msg)


# ---- reading ------------------------------------------------------------------------------------------------------

def load_texts(path=TEXTS):
    """English text -> its eight columns."""
    out = {}
    for n, line in enumerate(open(path, encoding="utf-8"), 1):
        line = line.rstrip("\n")
        if not line.strip() or line.startswith("#"):
            continue
        cols = [c.strip() for c in line.split("|")]
        need(len(cols) == len(LANGS), "settings_text.txt:%d: %d columns, not %d" % (n, len(cols), len(LANGS)))
        need(cols[0] not in out, "settings_text.txt:%d: %s is there twice" % (n, cols[0]))
        out[cols[0]] = cols
    return out


def split_when(text, where):
    for word in text.replace("+", " ").split():
        w = word.lstrip("!")
        if "=" in w:
            need(w.startswith("lang=") or KEY_RE.match(w.split("=", 1)[0]), "%s: when: %s" % (where, word))
        else:
            need(w in WORDS, "%s: when: there is no word %s" % (where, w))
    return text


def value_of(v, in_menu, where):
    """A value of the list, however it was written, with all its fields."""
    if isinstance(v, str):
        v = {"v": v}
    elif isinstance(v, list):
        v = {"v": v[0], "name": v[1]}
    need(not set(v) - {"v", "name", "sets", "when", "hidden"}, "%s: a value has v, name, sets, when, hidden" % where)
    sets = v.get("sets", "").split()
    for x in sets:
        need(re.match(r"^[A-Z0-9_]+=\S*$", x), "%s: sets: %s" % (where, x))
    return {"v": v.get("v", ""), "name": v.get("name", ""), "sets": sets, "when": split_when(v.get("when", ""), where),
            "hidden": bool(v.get("hidden"))}


def load(path=REGISTRY, texts=TEXTS):
    """The list, checked, each setting with every field filled in; its rows in the order of the file."""
    with open(path, "rb") as f:
        reg = tomllib.load(f)
    reg["text"] = load_texts(texts)
    keys, ids, used = {}, {}, set()

    def text(t, where):
        need(t in reg["text"] or PLAIN.match(t), "%s: \"%s\" is not in settings_text.txt" % (where, t))
        used.add(t)

    for t in list(reg["groups"]) + list(reg["words"]):
        text(t, "groups, words")
    for s in reg["setting"]:
        key = s.get("key", "")
        where = key or s.get("id", "")
        need(where, "a setting without key and id")
        need(not set(s) - FIELDS, "%s: unknown field %s" % (where, ", ".join(sorted(set(s) - FIELDS))))
        need(not key or KEY_RE.match(key), "%s: not a key" % where)
        need(s.get("place") in PLACES, "%s: place is one of %s" % (where, ", ".join(PLACES)))
        need(s.get("kind") in KINDS, "%s: kind is one of %s" % (where, ", ".join(KINDS)))
        need(s.get("apply", "live") in ("live", "restart"), "%s: apply is live or restart" % where)
        need(s.get("source", SOURCES[0]) in SOURCES, "%s: source is one of %s" % (where, ", ".join(SOURCES)))
        need(s.get("only", "f1") in ("f1", "launcher"), "%s: only is \"f1\" or \"launcher\"" % where)
        for f, d in (("id", key.lower()), ("apply", "live"), ("default", ""), ("when", ""), ("only", ""), ("found", ""), ("source", ""),
                     ("unit", ""), ("old", {}), ("note", ""), ("group", ""), ("name", ""), ("key", "")):
            s.setdefault(f, d)
        need(s["id"] not in ids, "%s: the id %s is there twice" % (where, s["id"]))
        ids[s["id"]] = s
        split_when(s["when"], where)
        in_menu = s["place"] != "none"
        if in_menu:
            text(s["name"], where)
            if s.get("opens"):
                need(s["kind"] == "toggle", "%s: opens is for a toggle" % where)
                text(s["opens"], where)
            need((s["place"] == "all") == bool(s["group"]), "%s: a group is for place = all" % where)
            need(not s["group"] or s["group"] in reg["groups"], "%s: no group %s" % (where, s["group"]))
            need(not s["note"], "%s: a row in a menu needs no note" % where)
        else:
            need(s["note"], "%s: place = none needs a note for docs/SETTINGS.md" % where)
            need(key, "%s: place = none is for keys" % where)
        need((s["kind"] == "action") == (not key and not s.get("values")), "%s: an action has no key and no values" % where)
        if key:
            keys.setdefault(key, s)       # a key with two rows (LD_AA: Upscaling, Anti-aliasing) goes by the first
        if s["kind"] == "toggle":
            s.setdefault("on", "1")
            s.setdefault("off", "")
            need(s["on"].split("|")[0] != s["off"].split("|")[0], "%s: on and off are the same" % where)
        if s["kind"] == "number":
            need(all(k in s for k in ("min", "max", "step", "shown")), "%s: a number needs min, max, step, shown" % where)
        s["values"] = [value_of(v, in_menu, where) for v in s.get("values", [])]
        for v in s["values"] if in_menu else []:
            text(v["name"], where)
        need(s["values"] or s["source"] or s["kind"] != "choice", "%s: a choice needs values or a source" % where)
        need(key or all(v["sets"] for v in s["values"]), "%s: without a key every value needs sets" % where)
        if s["id"] == "quality":
            for v in s["values"]:
                named = {x.split("=")[0] for x in v["sets"]}
                v["sets"] += [k + "=" for k in reg["quality_clears"] if k not in named]
    need("quality" in ids, "there is no quality row")
    for s in reg["setting"]:
        for v in s["values"]:
            for x in v["sets"]:
                need(x.split("=")[0] in keys, "%s: sets %s, which is not in the list" % (s["id"], x))
        for w in s["when"].replace("+", " ").split():
            need("=" not in w or w.lstrip("!").split("=")[0] in {"lang", *keys}, "%s: when: %s is not in the list" % (s["id"], w))
    for p in PAGES:
        n = sum(1 for s in reg["setting"] if s["place"] == p)
        need(n <= ROWS_ON_A_PAGE, "%s has %d rows; %d fit" % (p, n, ROWS_ON_A_PAGE))
    spare = sorted(set(reg["text"]) - used)
    need(not spare, "settings_text.txt: nobody uses: " + ", ".join(spare))
    reg["key"], reg["id"] = keys, ids
    return reg


def rows(reg, f1):
    """The rows of a menu in its order: the three pages, then All group by group."""
    out = []
    for p in PAGES:
        out += [s for s in reg["setting"] if s["place"] == p]
    for g in reg["groups"]:
        out += [s for s in reg["setting"] if s["place"] == "all" and s["group"] == g]
    return [s for s in out if s["only"] in ("", "f1" if f1 else "launcher")]


def columns(reg, text):
    """Its eight columns, "" where it is as in English."""
    c = list(reg["text"].get(text) or [text])
    c += [""] * (len(LANGS) - len(c))
    return [c[0]] + ["" if x == c[0] else x for x in c[1:]]


def num(x):
    return ("%d" % x) if float(x) == int(x) else repr(float(x))


def lit(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


# ---- the launcher's table -----------------------------------------------------------------------------------------

def launcher_table(reg):
    def names(t):
        c = columns(reg, t)
        while len(c) > 1 and not c[-1]:
            c.pop()
        return "new[] { " + ", ".join(lit(x) for x in c) + " }"

    L = ["// Made by GT5/scripts/settings_gen.py from GT5/config/settings.toml. Change that file, not this one.",
         "// Languages: " + ", ".join(LANGS) + "; empty or missing: as in English.",
         "namespace Gt5Launcher",
         "{",
         "    static class SettingsTable",
         "    {",
         "        public static readonly SetRow[] Rows =",
         "        {"]
    order = {}
    for s in rows(reg, False):
        order[s["place"]] = order.get(s["place"], 0) + 1
        f = ["Id = " + lit(s["id"]), "Place = " + lit(s["place"]), "Order = %d" % order[s["place"]], "Group = " + lit(s["group"]),
             "Kind = " + lit("bool" if s["kind"] == "toggle" else s["kind"]), "Key = " + lit(s["key"]), "Default = " + lit(s["default"]),
             "Live = " + ("true" if s["apply"] == "live" else "false"), "When = " + lit(" ".join(w for w in s["when"].split() if w != "smaa"))]
        if s["source"]:
            f.append("Source = " + lit(s["source"]))
        if s["kind"] == "toggle":
            f += ["On = " + lit(s["on"]), "Off = " + lit(s["off"])]
        if s["kind"] == "number":
            f += ["%s = %s" % (n, num(s[k])) for n, k in (("Min", "min"), ("Max", "max"), ("Step", "step"), ("Shown", "shown"))]
        if s["kind"] == "text":
            f += ["Max = " + num(s.get("max", 240)), "Hint = " + lit(s.get("hint", ""))]
        if s.get("opens"):
            f.append("Opens = " + names(s["opens"]))
        if s["unit"]:
            f.append("Unit = " + lit(s["unit"].strip()))
        L.append("            new SetRow { " + ", ".join(f) + ",")
        if s["group"]:
            L.append("                GroupName = " + names(s["group"]) + ",")
        L.append("                Name = " + names(s["name"]) + ("," if s["values"] else " },"))
        if s["values"]:
            L.append("                Choices = new[]")
            L.append("                {")
            for v in s["values"]:
                f = ["Value = " + lit(v["v"]), "Name = " + names(v["name"])]
                if v["when"]:
                    f.append("When = " + lit(v["when"]))
                if v["hidden"]:
                    f.append("Hidden = true")
                if v["sets"]:
                    f.append("Sets = new[] { " + ", ".join(lit(x) for x in v["sets"]) + " }")
                L.append("                    new SetChoice { " + ", ".join(f) + " },")
            L.append("                } },")
    L += ["        };",
          "",
          "        // Keys whose \"not set\" isn't their default: settings.bat always names them.",
          "        public static readonly string[][] AlwaysWritten =",
          "        {"]
    L += ["            new[] { %s, %s }," % (lit(s["key"]), lit(s["default"])) for s in reg["setting"] if s["default"]]
    L += ["        };",
          "",
          "        // Every key of the list, those in no menu too.",
          "        public static readonly string[] Keys =",
          "        {"]
    line = "           "
    for k in sorted(reg["key"]):
        if len(line) + len(k) + 4 > 150:
            L.append(line)
            line = "           "
        line += " " + lit(k) + ","
    L += [line,
          "        };",
          "",
          "        // Values older versions wrote: key, value, what it is now.",
          "        public static readonly string[][] Old =",
          "        {"]
    L += ["            new[] { %s, %s, %s }," % (lit(s["key"]), lit(a), lit(b)) for s in reg["setting"] for a, b in s["old"].items()]
    L += ["        };",
          "",
          "        // Words both menus use.",
          "        public static readonly string[][] Words =",
          "        {"]
    L += ["            %s," % names(w) for w in reg["words"]]
    L += ["        };",
          "    }",
          "}"]
    return "\n".join(L) + "\n"


# ---- the F1 menu's rows ---------------------------------------------------------------------------------------------

def c_lit(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def menu_list(reg):
    def names(t):
        c = columns(reg, t)
        while len(c) > 1 and not c[-1]:
            c.pop()
        return "{ " + ", ".join(c_lit(x) if x else "0" for x in c) + " }"

    L = ["// Made by GT5/scripts/settings_gen.py from GT5/config/settings.toml. Change that file, not this one.",
         "// Included by gt5_menu_rows.cpp. Languages: " + ", ".join(LANGS) + "; 0: as in English.",
         ""]
    calls = sorted({f for s in rows(reg, True) for f in re.findall(r"\b((?:gt5|ps3)_\w+)\(\)", s["found"])})
    L += ["extern \"C\" int %s(void);" % f for f in calls]
    L += ["", "namespace gt5m {", "",
          "const char* const k_group_name[][LANGS] = {"]
    L += ["    %s," % names(g) for g in reg["groups"]]
    L += ["};",
          "enum Word { " + ", ".join("W_" + re.sub(r"\W+", "_", w).strip("_").upper() for w in reg["words"]) + " };",
          "const char* const k_word[][LANGS] = {"]
    L += ["    %s," % names(w) for w in reg["words"]]
    L += ["};", ""]
    table = []
    for n, s in enumerate(rows(reg, True)):
        vals = "0, 0"
        if s["values"]:
            L.append("const ListValue k_v%d[] = {" % n)
            for v in s["values"]:
                L.append("    { %s, %s, %s, %s, %s }," % (c_lit(v["v"]), names(v["name"]), c_lit(v["when"]) if v["when"] else "0",
                                                          c_lit(" ".join(v["sets"])) if v["sets"] else "0", "true" if v["hidden"] else "false"))
            L.append("};")
            vals = "k_v%d, %d" % (n, len(s["values"]))
        number = "0, 0, 0, 0"
        if s["kind"] == "number":
            number = ", ".join(num(s[k]) for k in ("min", "max", "step", "shown"))
        table.append("    { %s, %s, P_%s, %d, K_%s, S_%s, %s, %s, %s, %s, %s, %s, %s, %s, %s }," % (
            c_lit(s["id"]), c_lit(s["key"]), s["place"].upper(), reg["groups"].index(s["group"]) if s["group"] else -1, s["kind"].upper(),
            (s["source"] or "list").upper(), "true" if s["apply"] == "live" else "false", names(s["name"]),
            c_lit(s["when"]) if s["when"] else "0", "[] { return (bool)(%s); }" % s["found"] if s["found"] else "0",
            c_lit(s.get("on", "")), c_lit(s.get("off", "")), number, c_lit(s["unit"]) if s["unit"] else "0", vals))
    L += ["", "const ListRow k_rows[] = {"] + table + ["};", "", "}  // namespace gt5m"]
    return "\n".join(L) + "\n"


# ---- the game's list of keys ----------------------------------------------------------------------------------------

def runtime_table(reg):
    L = ["/* Made by GT5's scripts/settings_gen.py from its config/settings.toml. Change that file, not this one.",
         " * Included by gt5_settings.c: every setting that is in a menu or in docs/SETTINGS.md, what it takes and whether a change",
         " * counts at once. What a player reads is in the menus' own lists. */",
         ""]
    order = sorted(reg["key"])
    table = []
    for n, key in enumerate(order):
        s = reg["key"][key]
        values, off = [s["on"].split("|")[0], s["off"].split("|")[0]] if s["kind"] == "toggle" else [], set()
        for x in reg["setting"]:              # LD_AA has two rows
            for v in x["values"] if x["key"] == key else []:
                for a in v["v"].split("|"):
                    if a not in values:
                        values.append(a)
                        if {"rtx", "fsr", "xess"} & set(v["when"].replace("!rtx", "").split()) or a == "xess_aa":
                            off.add(a)
        if s["source"] == "rates":
            values = list(RATES)
        ch = "0, 0"
        if values and s["kind"] in ("choice", "toggle"):
            L.append("static const gt5_choice k_c%d[] = {%s };   /* %s */" % (
                n, ",".join(" { %s, %s }" % (c_lit(v), "GT5_CF_UNAVAILABLE" if v in off else "0") for v in values), key))
            ch = "k_c%d, %d" % (n, len(values))
        flags = [f for f, on in (("GT5_SF_LAUNCHER", s["default"]), ("GT5_SF_NEEDS_HOST", s.get("host")), ("GT5_SF_NOT_ENV", s.get("launcher"))) if on]
        kind = {"toggle": "BOOL", "choice": "CHOICE", "text": "STRING"}.get(s["kind"]) or ("INT" if float(s["step"]) == int(s["step"]) else "FLOAT")
        table.append("    { %s, GT5_SET_%s, GT5_APPLY_%s, %s, %s, %s, %s, %s, %s }," % (
            c_lit(key), kind, s["apply"].upper(), " | ".join(flags) or "0", c_lit(s["default"]),
            c_lit(s["on"].split("|")[0]) if s["kind"] == "toggle" else "0", c_lit(s["off"].split("|")[0]) if s["kind"] == "toggle" else "0",
            ", ".join(num(s[k]) for k in ("min", "max", "step", "shown")) if s["kind"] == "number" else "0, 0, 0, 0", ch))
    L += ["", "static const gt5_setting_def k_defs[] = {"] + table + ["};", "",
          "/* Values older versions wrote, and what they are now. */",
          "static const struct { const char* key; const char* old_value; const char* value; } k_renamed[] = {"]
    L += ["    { %s, %s, %s }," % (c_lit(s["key"]), c_lit(a), c_lit(b)) for s in reg["setting"] for a, b in s["old"].items()]
    L += ["    { 0, 0, 0 }", "};"]
    return "\n".join(L) + "\n"


# ---- docs/SETTINGS.md ----------------------------------------------------------------------------------------------

DOC_MARKS = ("<!-- made by GT5/scripts/settings_gen.py -->", "<!-- end -->")
DOC_SOURCE = {"resolutions": "lines, `240` to `4320`; empty: the screen's", "rates": "`30`, `60`, `120`, ..., `max`; empty: the screen's",
              "monitors": "its number", "controllers": "empty: a wheel, if there is one; `off`: no wheel; a part of a wheel's name: that one", "languages": "`en`, `en-gb`, `ja`, `fr`, `it`, `de`, `es`, ..."}


def doc_values(s):
    """What a setting takes, for the third column."""
    def one(v, name):
        v = v.split("|")[0]
        return ("`%s`" % v if v else "empty") + ("" if not name or v and (name == v or name == v + s["unit"]) else " " + name)
    if s["kind"] == "toggle":
        return ", ".join((one(s["on"], "On"), one(s["off"], "Off"))) if s["place"] != "none" else ", ".join(
            "`%s`" % v for v in (s["on"].split("|")[0], s["off"].split("|")[0]) if v)
    if s["kind"] == "number":
        return "`%s` to `%s`%s" % (s["min"], s["max"], s["unit"].replace("%", " %") if s["unit"].startswith("%") else s["unit"])
    if s["source"] in DOC_SOURCE:
        return DOC_SOURCE[s["source"]]
    shown = [v for v in s["values"] if not v["hidden"]]
    if s["key"]:
        return ", ".join(one(v["v"], v["name"]) for v in shown) or "text"
    if s["id"] == "quality":
        return ", ".join(v["name"] for v in shown)
    full = lambda x: x.split("=")[0] + "=" + next((a for a in x.split("=", 1)[1].split("|") if a), "")
    sets = [[full(x) for x in v["sets"]] for v in shown]
    same = [{x.split("=")[1] for x in one_of} for one_of in sets]      # one number for all of them: Tyre grip
    if all(len(x) == 1 and next(iter(x)).isdigit() for x in same):
        numbers = sorted(int(next(iter(x))) for x in same)
        return "`%d` to `%d`, the same in each" % (numbers[0], numbers[-1])
    out = []
    for v, put in zip(shown, sets):
        text = "%s: %s" % (v["name"], " ".join("`%s`" % x for x, y in zip(put, v["sets"]) if not x.endswith("=") and y.count("|") < 3))
        if text not in out:
            out.append(text)
    return "; ".join(out)


def doc_tables(reg):
    """The menus' rows page by page, then what no menu has."""
    out = []
    pages = [("Graphics", [s for s in reg["setting"] if s["place"] == "graphics"]), ("Controls", [s for s in reg["setting"] if s["place"] == "controls"]),
             ("Game", [s for s in reg["setting"] if s["place"] == "game"])]
    pages += [("All settings: " + g, [s for s in reg["setting"] if s["place"] == "all" and s["group"] == g]) for g in reg["groups"]]
    for title, those in pages:
        lines = []
        for s in those:
            if s["kind"] == "action":
                continue
            keys = [s["key"]] if s["key"] else [] if s["id"] == "quality" else sorted({x.split("=")[0] for v in s["values"] for x in v["sets"]})
            lines.append("| %s | %s | %s |" % (s["name"], ", ".join("`%s`" % k for k in keys), doc_values(s)))
        if lines:
            out += ["## " + title, "", "| | `settings.bat` | |", "|---|---|---|"] + lines + [""]
    out += ["## In no menu", "", "| `settings.bat` | Values | |", "|---|---|---|"]
    out += ["| `%s` | %s | %s |" % (s["key"], doc_values(s), s["note"]) for s in sorted(reg["setting"], key=lambda s: s["key"]) if s["place"] == "none"]
    return "\n".join(out)


def doc_file(reg):
    with open(DOC, encoding="utf-8") as f:
        have = f.read()
    a, b = have.find(DOC_MARKS[0]), have.find(DOC_MARKS[1])
    need(0 <= a < b, "docs/SETTINGS.md: its two marks are gone")
    return have[:a] + DOC_MARKS[0] + "\n\n" + doc_tables(reg) + "\n\n" + have[b:]


# ---- writing ------------------------------------------------------------------------------------------------------

def outputs(reg, runtime=None):
    """path -> text, for everything the list makes."""
    out = {LAUNCHER_TABLE: launcher_table(reg), MENU_LIST: menu_list(reg), DOC: doc_file(reg)}
    if runtime:
        out[os.path.join(runtime, "runtime", "settings", "gt5_settings_table.h")] = runtime_table(reg)
    return out


def run(reg, write=True, runtime=None):
    """Writes the files that differ; returns their names."""
    differ = []
    for path, text in outputs(reg, runtime).items():
        data = text.encode("utf-8")
        try:
            with open(path, "rb") as f:
                have = f.read().replace(b"\r\n", b"\n")
        except FileNotFoundError:
            have = None
        if have != data:
            differ.append(os.path.basename(path))
            if write:
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, "wb") as f:
                    f.write(data)
    return differ


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--check", action="store_true", help="change nothing; exit 1 when a file is out of step")
    ap.add_argument("--runtime", help="the runtime's tree")
    a = ap.parse_args()
    try:
        reg = load()
        differ = run(reg, write=not a.check, runtime=a.runtime)
    except RegistryError as e:
        print("settings_gen: " + str(e))
        return 2
    if a.check:
        for d in differ:
            print("out of step: " + d)
        print("settings_gen --check: %s" % ("FAILED (run settings_gen.py)" if differ else "all files match the list"))
        return 1 if differ else 0
    print("settings_gen: " + ("wrote " + ", ".join(differ) if differ else "nothing to change"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
