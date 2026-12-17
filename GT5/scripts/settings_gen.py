"""settings_gen.py: makes the hand-kept copies of the settings from the registry, GT5/config/settings.toml.

    python GT5/scripts/settings_gen.py                write the generated blocks (launcher, F1 menu)
    python GT5/scripts/settings_gen.py --check        change nothing; exit 1 when a generated block is not what the
                                                      registry makes (someone edited it, or the registry changed)
    python GT5/scripts/settings_gen.py --preview DIR  also write what the other generators make, for review: the
                                                      README's rows, the translators' list, a C header with one
                                                      reader per switch (not used by the build yet)

A generated block is the lines between "<settings-gen NAME>" and "</settings-gen NAME>" comments:
    share_docs/launcher/GT5Launcher.cs   launcher-texts PAGE (in class T), launcher-keys PAGE (Settings.Defaults),
                                         launcher-preset NAME (the ladder's tables), launcher-rows PAGE (Build<Page>Page)
    GT5/src/menu/gt5_menu_ui.cpp         menu-rows (the F1 arrays settings_page() draws)
Everything outside the markers stays hand-written: page headings, show conditions (gt5_*_found()), the code that runs
when a row changes. Files keep their encoding (BOM) and line ends. Needs Python 3.11+ (tomllib); reads and
writes only the files above.
"""
import argparse, os, re, sys, tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
GT5 = os.path.dirname(HERE)
ROOT = os.path.dirname(GT5)
REGISTRY = os.path.join(GT5, "config", "settings.toml")
LAUNCHER = os.path.join(ROOT, "share_docs", "launcher", "GT5Launcher.cs")
MENU_UI = os.path.join(GT5, "src", "menu", "gt5_menu_ui.cpp")

KEY_RE = re.compile(r"^[A-Z][A-Z0-9]*_[A-Z0-9_]*[A-Z0-9]$")
TYPES = {"bool", "choice", "int", "float", "text"}
VISIBILITY = {"player", "advanced", "developer"}
RENDERERS = {"both", "dx12", "vulkan"}
MENU_PAGES = {"display", "performance", "controls", "game", "sound", "about", "none"}
WIDTH = 150       # longer generated C# lines are wrapped between list items


class RegistryError(Exception):
    pass


# ---- the registry -------------------------------------------------------------------------------------------------

def load(path=REGISTRY):
    with open(path, "rb") as f:
        reg = tomllib.load(f)
    check_registry(reg)
    return reg


def need(cond, msg):
    if not cond:
        raise RegistryError(msg)


def choices_of(reg, s):
    """A setting's choice items: its own list, or the [choices.NAME] list it names."""
    c = s.get("choices")
    if isinstance(c, str):
        need(c in reg.get("choices", {}), "%s: no [choices.%s]" % (s["key"], c))
        return reg["choices"][c]["items"]
    return c or []


def check_registry(reg):
    seen = set()
    texts = {}

    def text(where, t):
        need(isinstance(t, dict) and t.get("en"), "%s: a text needs en" % where)
        if t.get("t") and not t.get("shared"):
            prev = texts.setdefault(t["t"], (t["en"], t.get("zh")))
            need(prev == (t["en"], t.get("zh")), "%s: launcher text %s has two different wordings" % (where, t["t"]))

    for name, page in reg.get("page", {}).items():
        for part in ("title", "intro", "more"):
            if part in page:
                text("page %s %s" % (name, part), page[part])
        for g, grp in page.get("group", {}).items():
            text("page %s group %s title" % (name, g), grp.get("title"))
            need(grp["title"].get("t"), "page %s group %s: its title needs t (the launcher's text key)" % (name, g))
            need(isinstance(grp.get("fold", False), bool), "page %s group %s: fold is true or false" % (name, g))
            if "help" in grp:
                text("page %s group %s help" % (name, g), grp["help"])
                need(grp["help"].get("t"), "page %s group %s: its help needs t (the launcher's text key)" % (name, g))
    for s in reg.get("setting", []):
        k = s.get("key", "?")
        need(KEY_RE.match(k), "%s: not a switch name (CAPITALS_WITH_UNDERSCORES)" % k)
        need(k not in seen, "%s: listed twice" % k)
        seen.add(k)
        need(s.get("type") in TYPES, "%s: type must be one of %s" % (k, sorted(TYPES)))
        need(isinstance(s.get("default"), str), "%s: default must be a string (\"\" = not set)" % k)
        need(s.get("apply") in ("live", "restart"), "%s: apply must be live or restart" % k)
        need(s.get("visibility") in VISIBILITY, "%s: visibility must be one of %s" % (k, sorted(VISIBILITY)))
        need(s.get("renderers") in RENDERERS, "%s: renderers must be one of %s" % (k, sorted(RENDERERS)))
        if s["visibility"] == "player":
            need("label" in s and "help" in s, "%s: a player's switch needs label and help" % k)
        for part in ("label", "help"):
            if part in s:
                text(k + " " + part, s[part])
        if s["type"] == "bool":
            need(isinstance(s.get("on_value"), str) and s["on_value"], "%s: a bool needs on_value" % k)
        if s["type"] in ("int", "float"):
            n = s.get("number") or {}
            for f in ("min", "max", "step", "shown_unset"):
                need(isinstance(n.get(f), (int, float)), "%s: a number needs number.%s" % (k, f))
            need(n["min"] <= n["shown_unset"] <= n["max"], "%s: number.shown_unset is outside min..max" % k)
            need(s["type"] == "float" or all(float(n[f]) == int(n[f]) for f in ("min", "max", "step", "shown_unset")),
                 "%s: an int has whole numbers only" % k)
        if s["type"] == "choice":
            items = choices_of(reg, s)
            need(items, "%s: a choice needs choices" % k)
            values = [c["value"] for c in items]
            need(len(values) == len(set(values)), "%s: a value is listed twice" % k)
            for c in items:
                text("%s value %r" % (k, c["value"]), c)
            if "menu" in s:
                need(s["menu"].get("choices_array"), "%s: menu.choices_array (the F1 list's C name) is missing" % k)
        if "launcher" in s:
            need(s["launcher"].get("page") in reg.get("page", {}), "%s: launcher.page has no [page.NAME]" % k)
        if "menu" in s:
            need(s["menu"].get("page") in MENU_PAGES, "%s: menu.page must be one of %s" % (k, sorted(MENU_PAGES)))
    for name, p in reg.get("preset", {}).items():
        n = len(p["steps"])
        need(p["key"] in seen, "preset %s: its key %s is not a [[setting]]" % (name, p["key"]))
        for key, vals in p["set"].items():
            need(KEY_RE.match(key), "preset %s: %s is not a switch name" % (name, key))
            need(len(vals) == n, "preset %s: %s has %d values for %d steps" % (name, key, len(vals), n))
    for a in reg.get("menu_array", []):
        need(a.get("kind") in ("rows", "row", "preset"), "menu_array %s: kind must be rows, row or preset" % a.get("name"))
        if a["kind"] == "preset":
            need(a["name"] in reg.get("preset", {}), "menu_array %s: no [preset.%s]" % (a["name"], a["name"]))
            continue
        for key in a["keys"]:
            s = setting(reg, key)
            need(s and "menu" in s, "menu_array %s: %s is not a [[setting]] with a [setting.menu]" % (a["name"], key))
        need(a["kind"] == "rows" or len(a["keys"]) == 1, "menu_array %s: a row has one key" % a["name"])
    for name in reg.get("page", {}):
        page_groups(reg, name)   # raises when a group's rows are not on the page, out of order or overlap


def page_groups(reg, page):
    """A page's boxes ([page.NAME.group.X]: title, first, last; fold = true: a box the player opens and closes, with an
    optional help line under its title): {first key: (title, last key, X, the group)}. Each runs from its first row to
    its last in the page's order; boxes do not overlap."""
    keys = [s["key"] for s in page_settings(reg, page)]
    out, spans = {}, []
    for g, grp in reg["page"][page].get("group", {}).items():
        a, b = grp.get("first"), grp.get("last")
        need(a in keys and b in keys, "page %s group %s: first and last must be rows of the page" % (page, g))
        i, j = keys.index(a), keys.index(b)
        need(i <= j, "page %s group %s: its first row comes after its last" % (page, g))
        need(all(j2 < i or i2 > j for i2, j2 in spans), "page %s group %s: overlaps another group" % (page, g))
        spans.append((i, j))
        out[a] = (grp["title"], b, g, grp)
    return out


def setting(reg, key):
    return next((s for s in reg.get("setting", []) if s["key"] == key), None)


# ---- strings for C# and C -----------------------------------------------------------------------------------------

def lit(s):
    """A C# or C string literal (the texts here have no control characters)."""
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def c_lit(s):
    return lit(s) if s is not None else "NULL"


def num(x):
    """A number as the hand-written rows have it: 5, -20, 0.5."""
    return str(int(x)) if float(x) == int(x) else repr(float(x))


def wrap(head, items, tail, indent, cont):
    """head + items joined by ", " + tail, broken between items when longer than WIDTH; continuation lines start at
    `cont` spaces."""
    lines, cur = [], indent + head
    for i, it in enumerate(items):
        piece = it + (", " if i < len(items) - 1 else "")
        if len(cur) + len(piece.rstrip()) > WIDTH and cur.strip():
            lines.append(cur.rstrip())
            cur = " " * cont
        cur += piece
    lines.append(cur + tail)
    return lines


# ---- the launcher -------------------------------------------------------------------------------------------------

def page_settings(reg, page):
    return [s for s in reg.get("setting", []) if s.get("launcher", {}).get("page") == page]


def launcher_texts(reg, page, indent):
    """class T's entries the page owns: its heading texts, then each row's label, help and choice texts."""
    out, done = [], set()

    def emit(t):
        if not t or not t.get("t") or t.get("shared") or t["t"] in done:
            return
        done.add(t["t"])
        head = "{ %s, new[] { " % lit(t["t"])
        one = indent + head + lit(t["en"]) + ", " + lit(t.get("zh") or "") + " } },"
        if len(one) <= WIDTH or t.get("zh") is None:
            out.append(one)
        else:
            out.append(indent + head + lit(t["en"]) + ",")
            out.append(" " * (len(indent) + len(head)) + lit(t.get("zh") or "") + " } },")
    pg = reg["page"][page]
    for part in ("title", "intro", "more"):
        emit(pg.get(part))
    for grp in pg.get("group", {}).values():
        emit(grp["title"])
        emit(grp.get("help"))
    for s in page_settings(reg, page):
        emit(s.get("label"))
        emit(s.get("help"))
        if s["type"] == "choice":
            for c in choices_of(reg, s):
                emit(c)
    return out


def launcher_keys(reg, page, indent):
    items = ["new[] { %s, %s }" % (lit(s["key"]), lit(s["default"])) for s in page_settings(reg, page)
             if s["launcher"].get("key_list")]
    out = []
    for i in range(0, len(items), 6):
        out.append(indent + ", ".join(items[i:i + 6]) + ",")
    return out


def launcher_choice(c):
    label = "T.Get(%s)" % lit(c["t"]) if c.get("t") else lit(c["en"])
    return "new Choice(%s, %s)" % (lit(c["value"]), label)


def launcher_rows(reg, page, indent):
    out, boxes, box_last, fold = [], page_groups(reg, page), None, False
    for s in page_settings(reg, page):
        if s["key"] in boxes:   # a box's rows: BeginBox before its first, EndBox after its last (the launcher's [box])
            title, box_last, gname, grp = boxes[s["key"]]
            fold = bool(grp.get("fold"))
            if fold:            # [fold] closed until the player opens it (BeginFold / EndFold)
                help_ = "T.Get(%s)" % lit(grp["help"]["t"]) if grp.get("help") else "null"
                out.append(indent + "y = BeginFold(p, T.Get(%s), %s, %s, y);" % (lit(title["t"]), help_, lit(gname)))
            else:
                out.append(indent + "y = BeginBox(p, T.Get(%s), y);" % lit(title["t"]))
        L = s["launcher"]
        y = "y + %d" % L["gap"] if L.get("gap") else "y"
        label, help_ = lit(s["label"]["t"]), lit(s["help"]["t"]) if s.get("help", {}).get("t") else "null"
        if "help" in L:       # the launcher row's own help: "" = none, or another text's key (one help under a group)
            help_ = lit(L["help"]) if L["help"] else "null"
        if s["type"] == "choice":
            items = [launcher_choice(c) for c in choices_of(reg, s)]
            head = "y = AddCombo(p, %s, %s, %s, new[] { " % (label, help_, lit(s["key"]))
            out += wrap(head, items, " }, %s);" % y, indent, len(indent) + 4)
        elif s["type"] == "bool":
            out.append(indent + "y = AddCheck(p, %s, %s, %s, %s, %s);" % (label, help_, lit(s["key"]), lit(s["on_value"]), y))
        elif s["type"] in ("int", "float"):
            n = s["number"]
            out.append(indent + "y = AddNumber(p, %s, %s, %s, %sm, %sm, %sm, %sm, %d, %s, %s);"
                       % (label, help_, lit(s["key"]), num(n["min"]), num(n["max"]), num(n["step"]), num(n["shown_unset"]),
                          n.get("decimals", 0), lit(n.get("unit", "")), y))
        else:
            raise RegistryError("%s: the launcher generator has no %s rows yet" % (s["key"], s["type"]))
        if L.get("after"):
            out.append(indent + L["after"])
        if s["key"] == box_last:
            out.append(indent + ("y = EndFold(p, y);" if fold else "y = EndBox(p, y);"))
            box_last, fold = None, False
    return out


def preset_table(p):
    """The ladder's columns padded as the hand-written tables were."""
    rows = [[k] + list(v) for k, v in p["set"].items()]
    widths = [max(len(lit(r[i])) for r in rows) for i in range(len(rows[0]))]
    return rows, widths


def launcher_preset(reg, name, indent):
    p = reg["preset"][name]
    steps_name, table_name = p["launcher_names"]
    rows, widths = preset_table(p)
    out = [indent + "static readonly string[] %s = { %s };" % (steps_name, ", ".join(lit(s) for s in p["steps"])),
           indent + "static readonly string[][] %s =" % table_name, indent + "{"]
    for r in rows:
        cells = [(lit(v) + ",").ljust(widths[i] + 2) for i, v in enumerate(r[:-1])] + [lit(r[-1])]
        out.append(indent + "    new[] { " + "".join(cells).rstrip() + " },")
    out.append(indent + "};")
    return out


# ---- the F1 menu --------------------------------------------------------------------------------------------------

def menu_choices(name, items, indent):
    width = max(len(lit(c["value"])) for c in items) + 1
    out = [indent + "const gt5_choice %s[] = {" % name]
    for c in items:
        out.append(indent + "    { " + (lit(c["value"]) + ",").ljust(width + 1) + "%s, %s, 0 }," % (lit(c["en"]), c_lit(c.get("zh"))))
    out.append(indent + "};")
    return out


def menu_def(reg, s, indent):
    """The 19 fields of a gt5_setting_def, as the hand-written rows have them."""
    m = s["menu"]
    t = {"bool": "GT5_SET_BOOL", "choice": "GT5_SET_CHOICE", "int": "GT5_SET_INT", "float": "GT5_SET_FLOAT",
         "text": "GT5_SET_STRING"}[s["type"]]
    apply_ = "GT5_APPLY_LIVE" if s["apply"] == "live" else "GT5_APPLY_RESTART"
    lines = ["%s, %s, %s, GT5_PAGE_%s, 0, %s," % (lit(s["key"]), t, apply_, m["page"].upper(), lit(s["default"])),
             "%s, %s," % (lit(s["label"]["en"]), c_lit(s["label"].get("zh")))]
    h = s.get("help")
    lines += ["%s," % c_lit(h["en"]), "%s," % c_lit(h.get("zh"))] if h else ["NULL, NULL,"]
    if s["type"] == "bool":
        lines.append('%s, "", 0, 0, 0, 0, NULL, NULL, 0' % lit(s["on_value"]))
    elif s["type"] == "choice":
        a = m["choices_array"]
        lines.append("NULL, NULL, 0, 0, 0, 0, NULL, %s, (int)(sizeof %s / sizeof %s[0])" % (a, a, a))
    elif s["type"] in ("int", "float"):
        n = s["number"]
        lines.append("NULL, NULL, %s, %s, %s, %s, %s, NULL, 0" % (num(n["min"]), num(n["max"]), num(n["step"]),
                                                               num(n["shown_unset"]), c_lit(n.get("unit") or None)))
    else:
        raise RegistryError("%s: the menu generator has no %s rows yet" % (s["key"], s["type"]))
    return lines


def menu_rows(reg, indent):
    out, made = [], set()
    for a in reg.get("menu_array", []):
        if a.get("note"):
            if out:
                out.append("")
            out += [indent + ("// " + l).rstrip() for l in a["note"].split("\n")]
        if a["kind"] == "preset":
            p = reg["preset"][a["name"]]
            n_name, steps_name, keys_name = p["menu_names"]
            rows, widths = preset_table(p)
            out.append(indent + "const int %s = %d;" % (n_name, len(p["steps"])))
            out.append(indent + "const char* const %s[%s] = { %s };" % (steps_name, n_name, ", ".join(lit(s) for s in p["steps"])))
            out.append(indent + "const struct { const char* key; const char* v[%s]; } %s[] = {" % (n_name, keys_name))
            for r in rows:
                vals = [(lit(v) + ",").ljust(widths[i + 1] + 2) for i, v in enumerate(r[1:-1])] + [lit(r[-1])]
                out.append(indent + "    { " + (lit(r[0]) + ",").ljust(widths[0] + 2) + "{ " + "".join(vals).rstrip() + " } },")
            out.append(indent + "};")
            continue
        settings = [setting(reg, k) for k in a["keys"]]
        for s in settings:
            if s["type"] == "choice" and s["menu"]["choices_array"] not in made:
                made.add(s["menu"]["choices_array"])
                out += menu_choices(s["menu"]["choices_array"], choices_of(reg, s), indent)
        if a["kind"] == "row":
            body = menu_def(reg, settings[0], indent)
            out.append(indent + "const gt5_setting_def %s = {" % a["name"])
            out += [indent + "    " + l for l in body[:-1]]
            out.append(indent + "    " + body[-1] + " };")
        else:
            out.append(indent + "const gt5_setting_def %s[] = {" % a["name"])
            for s in settings:
                body = menu_def(reg, s, indent)
                out.append(indent + "    { " + body[0])
                out += [indent + "      " + l for l in body[1:-1]]
                out.append(indent + "      " + body[-1] + " },")
            out.append(indent + "};")
    return out


# ---- blocks in files ----------------------------------------------------------------------------------------------

def blocks_for(reg):
    """(file, block name) -> function(indent) giving the block's lines."""
    out = {}
    for page in reg.get("page", {}):
        if page_settings(reg, page):
            out[(LAUNCHER, "launcher-texts " + page)] = lambda ind, p=page: launcher_texts(reg, p, ind)
            out[(LAUNCHER, "launcher-keys " + page)] = lambda ind, p=page: launcher_keys(reg, p, ind)
            out[(LAUNCHER, "launcher-rows " + page)] = lambda ind, p=page: launcher_rows(reg, p, ind)
    for name, p in reg.get("preset", {}).items():
        if p.get("launcher_names"):
            out[(LAUNCHER, "launcher-preset " + name)] = lambda ind, n=name: launcher_preset(reg, n, ind)
    if reg.get("menu_array"):
        out[(MENU_UI, "menu-rows")] = lambda ind: menu_rows(reg, ind)
    return out


class Text:
    """A source file's lines, with its BOM and line end kept."""

    def __init__(self, path):
        raw = open(path, "rb").read()
        self.path = path
        self.bom = raw.startswith(b"\xef\xbb\xbf")
        text = raw.decode("utf-8-sig")
        self.nl = "\r\n" if "\r\n" in text else "\n"
        self.lines = text.split(self.nl)

    def bytes(self):
        return (b"\xef\xbb\xbf" if self.bom else b"") + self.nl.join(self.lines).encode("utf-8")


def find_block(lines, name, path):
    start = [i for i, l in enumerate(lines) if "<settings-gen %s>" % name in l]
    end = [i for i, l in enumerate(lines) if "</settings-gen %s>" % name in l]
    if len(start) != 1 or len(end) != 1 or end[0] < start[0]:
        raise RegistryError("%s: needs exactly one <settings-gen %s> ... </settings-gen %s> pair"
                            % (os.path.basename(path), name, name))
    return start[0], end[0]


def run(reg, write):
    """Returns the names of the blocks that differ from what the registry makes (and writes them when asked)."""
    files, differ = {}, []
    for (path, name), make in blocks_for(reg).items():
        f = files.setdefault(path, Text(path))
        a, b = find_block(f.lines, name, path)
        indent = re.match(r"\s*", f.lines[a]).group(0)
        new = make(indent)
        if f.lines[a + 1:b] != new:
            differ.append("%s: %s" % (os.path.basename(path), name))
            f.lines[a + 1:b] = new
    for path, f in files.items():
        markers = set(re.findall(r"<settings-gen ([^>]+)>", "\n".join(f.lines)))
        unknown = sorted(m for m in markers if (path, m) not in blocks_for(reg))
        if unknown:
            raise RegistryError("%s: blocks the registry makes nothing for: %s" % (os.path.basename(path), ", ".join(unknown)))
        if write:
            data = f.bytes()
            if data != open(path, "rb").read():
                open(path, "wb").write(data)
    return differ


# ---- previews: README rows, the translators' list, a C header -----------------------------------------------------

def readme_rows(reg):
    out = ["| In `GT5\\settings.bat` | What it does |", "|---|---|"]
    for s in reg.get("setting", []):
        if s["visibility"] == "developer":
            continue
        if s["type"] == "bool":
            name = "%s=%s" % (s["key"], s["on_value"])
        elif s["type"] == "choice":
            vals = [c["value"] for c in choices_of(reg, s) if c["value"]]
            name = "%s=%s" % (s["key"], "/".join(vals[:4]) + ("/..." if len(vals) > 4 else ""))
        elif s["type"] in ("int", "float"):
            name = "%s=%s..%s" % (s["key"], num(s["number"]["min"]), num(s["number"]["max"]))
        else:
            name = s["key"]
        where = []
        if "launcher" in s:
            where.append("launcher: %s > **%s**" % (reg["page"][s["launcher"]["page"]].get("title", {}).get("en", "").split(":")[0]
                                                   or s["launcher"]["page"].capitalize(), s["label"]["en"]))
        if "menu" in s:
            where.append("F1: %s" % s["menu"]["page"].capitalize())
        when = "" if s["apply"] == "live" else " From the next start."
        out.append("| `%s` | %s%s (%s) |" % (name, s["help"]["en"], when, "; ".join(where)))
    return out


def strings_list(reg):
    """What gen_lang.py extract lists for these rows: every English text once, with where it is from."""
    out, seen = [], set()

    def add(t, where):
        if t and t["en"] not in seen and re.search(r"[A-Za-z]", t["en"]):
            seen.add(t["en"])
            out.append("# %s\n%s\t" % (where, t["en"]))
    for name, page in reg.get("page", {}).items():
        for part in ("title", "intro", "more"):
            add(page.get(part), "launcher %s" % (page.get(part) or {}).get("t"))
        for grp in page.get("group", {}).values():
            add(grp["title"], "launcher %s" % grp["title"]["t"])
            if grp.get("help"):
                add(grp["help"], "launcher %s" % grp["help"]["t"])
    for s in reg.get("setting", []):
        add(s.get("label"), s["key"] + " label")
        add(s.get("help"), s["key"] + " help")
        for c in choices_of(reg, s) if s["type"] == "choice" else []:
            add(c, "%s = %s" % (s["key"], c["value"] or '""'))
    return out


def c_name(key):
    return "gt5s_" + key.lower()


def c_header(reg):
    """One reader per switch, parsed once each time the settings change (gt5_settings_gen counts the changes)."""
    out = ["/* gt5_settings_keys.h: made by GT5/scripts/settings_gen.py from GT5/config/settings.toml. Do not edit.",
           " * One reader per switch: the value is parsed once after each change of the settings (gt5_settings_gen),",
           " * not at every call. A choice of words reads as its index in the list (0 = the first, the default); a choice of",
           " * numbers reads as the number, and unset as -1 when 0 is one of the choices. */",
           "#pragma once", '#include "gt5_settings.h"', "#include <string.h>", ""]
    for s in reg.get("setting", []):
        k, f = s["key"], c_name(s["key"])
        out.append("/* %s: %s (%s, %s) */" % (k, s["label"]["en"], s["type"], s["apply"]))
        if s["type"] == "bool":
            body = "v = gt5_setting_is(%s, %s);" % (lit(k), lit(s["on_value"]))
        elif s["type"] == "choice" and all(re.match(r"^\d*$", c["value"]) for c in choices_of(reg, s)):
            # unset must not read as a value the list offers: "0" is Off in some lists (shadow layers, lamp shadows)
            unset = -1 if any(c["value"] == "0" for c in choices_of(reg, s)) else 0
            body = "v = gt5_setting_int(%s, %d);   /* %d = %s */" % (lit(k), unset, unset, choices_of(reg, s)[0]["en"])
        elif s["type"] == "choice":
            items = choices_of(reg, s)
            enum = "enum { " + ", ".join("%s_%s = %d" % (f.upper(), re.sub(r"\W", "_", c["value"] or "default").upper(), i)
                                          for i, c in enumerate(items)) + " };"
            out.append(enum)
            vals = ", ".join(lit(c["value"]) for c in items)
            body = ("char b[32]; static const char* const k[] = { %s }; gt5_setting_str(%s, b, sizeof b); v = 0; "
                    "for (int i = 1; i < %d; i++) if (!strcmp(b, k[i])) v = i;" % (vals, lit(k), len(items)))
        elif s["type"] == "int":
            body = "v = gt5_setting_int(%s, %s);" % (lit(k), num(s["number"]["shown_unset"]))
        elif s["type"] == "float":
            body = "v = gt5_setting_float(%s, %s);" % (lit(k), repr(float(s["number"]["shown_unset"])))
        else:
            continue
        ctype = "double" if s["type"] == "float" else "int"
        out.append("static inline %s %s(void)" % (ctype, f))
        out.append("{")
        out.append("    static unsigned gen = ~0u; static %s v;" % ctype)
        out.append("    unsigned g = gt5_settings_gen();")
        out.append("    if (gen != g) { %s gen = g; }" % body)
        out.append("    return v;")
        out.append("}")
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--check", action="store_true", help="change nothing; exit 1 when a block is out of step")
    ap.add_argument("--preview", metavar="DIR", help="also write the README rows, the translators' list and a C header here")
    a = ap.parse_args()
    try:
        reg = load()
        differ = run(reg, write=not a.check)
    except RegistryError as e:
        print("settings_gen: " + str(e))
        return 2
    if a.preview:
        os.makedirs(a.preview, exist_ok=True)
        for name, lines in (("readme_rows.md", readme_rows(reg)), ("strings_from_registry.txt", strings_list(reg)),
                            ("gt5_settings_keys.h", c_header(reg))):
            open(os.path.join(a.preview, name), "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
        print("previews in " + a.preview)
    if a.check:
        for d in differ:
            print("out of step: " + d)
        print("settings_gen --check: %s" % ("FAILED (run settings_gen.py)" if differ else "all generated blocks match the registry"))
        return 1 if differ else 0
    print("settings_gen: %d block(s) written%s" % (len(differ), (": " + ", ".join(differ)) if differ else " (none changed)"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
