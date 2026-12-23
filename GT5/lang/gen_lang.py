"""gen_lang.py: the launcher's and the in-game menu's translations.

GT5/lang/<code>.txt holds one language: lines "English<TAB>translation" (UTF-8, '#' starts a comment line,
\\n is a new line inside a text). The English side is the text exactly as the launcher and the menu have it,
so a text that changes in English simply shows in English until its translation is updated.
The launcher embeds the .txt files (build-launcher.ps1); the game reads src/menu/gt5_lang_data.h, which this
script writes from them. Chinese stays where it is (the zh columns in the sources).

  python gen_lang.py extract   writes strings_en.txt: every English text of the launcher and the menu
  python gen_lang.py header    writes ../src/menu/gt5_lang_data.h from the <code>.txt files
  python gen_lang.py check     per language: missing and stale lines, placeholders that differ
"""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
GT5 = os.path.dirname(HERE)
BASE = os.path.dirname(GT5)
def first(*paths):
    return next((p for p in paths if os.path.exists(p)), paths[0])


# the development tree (share_docs/launcher) or a clone of the public repository (launcher/); ps3recomp next to GT5
# or in GT5/deps
LAUNCHER = first(os.path.join(BASE, "share_docs", "launcher", "GT5Launcher.cs"), os.path.join(BASE, "launcher", "GT5Launcher.cs"))
# The settings table comes from the CURRENT runtime: the fork repository (dev tree: BASE/runtime; a worktree pair:
# the runtime worktree beside this one), then a player's GT5/deps copy. BASE/ps3recomp is the old upstream checkout
# of the dev tree (stale since November: reading it dropped newer F1 rows from the translations) and comes last.
SETTINGS = first(os.path.join(os.environ.get("GT5_LINUX_RUNTIME") or BASE, "runtime", "settings"),   # as flow.py sets it
                 os.path.join(os.path.dirname(BASE), "runtime", "runtime", "settings"),
                 os.path.join(BASE, "runtime", "runtime", "settings"),
                 os.path.join(GT5, "deps", "ps3recomp", "runtime", "settings"),
                 os.path.join(BASE, "ps3recomp", "runtime", "settings"))
MENU = [os.path.join(GT5, "src", "menu", n) for n in ("gt5_menu_ui.cpp", "gt5_menu.cpp", "gt5_binds.c", "gt5_hud_edit_ui.h", "gt5_photo.cpp", "gt5_camera_path.cpp", "gt5_menu_wlook.cpp", "gt5_drift_ui.cpp")] + \
       [os.path.join(SETTINGS, n) for n in ("gt5_settings_table.h", "gt5_settings.c")]
HEADER = os.path.join(GT5, "src", "menu", "gt5_lang_data.h")
# code, name in its own language: the order the launcher and the menu list them in
LANGS = [("es", "Español"), ("pt-br", "Português (Brasil)"), ("fr", "Français"), ("it", "Italiano"), ("de", "Deutsch")]
CJK = re.compile(r"[\u3000-\u30ff\u4e00-\u9fff\uff00-\uffef]")
ESC = {"n": "\n", "r": "\r", "t": "\t", '"': '"', "'": "'", "\\": "\\", "0": "\0", "a": "\a", "b": "\b", "f": "\f", "v": "\v", "?": "?"}


def tokens(src, csharp):
    """String literals (decoded, adjacent C ones joined) and single punctuation/word tokens; comments dropped."""
    out, i, n = [], 0, len(src)
    while i < n:
        c = src[i]
        if src.startswith("//", i):
            i = src.find("\n", i)
            i = n if i < 0 else i
        elif src.startswith("/*", i):
            i = src.find("*/", i + 2) + 2
        elif c == '"' or (csharp and c == "@" and i + 1 < n and src[i + 1] == '"') or (not csharp and c in "uLU8" and re.match(r'(u8|u|U|L)"', src[i:i + 3])):
            verbatim = c == "@"
            if c != '"':
                i = src.index('"', i)
            i += 1
            buf = []
            while True:
                ch = src[i]
                if verbatim:
                    if ch == '"':
                        if i + 1 < n and src[i + 1] == '"':
                            buf.append('"'); i += 2; continue
                        i += 1; break
                    buf.append(ch); i += 1; continue
                if ch == '"':
                    i += 1; break
                if ch == "\\":
                    e = src[i + 1]
                    if e == "u":
                        buf.append(chr(int(src[i + 2:i + 6], 16))); i += 6; continue
                    if e == "x":
                        m = re.match(r"[0-9a-fA-F]{1,2}", src[i + 2:])
                        buf.append(chr(int(m.group(0), 16))); i += 2 + len(m.group(0)); continue
                    buf.append(ESC.get(e, e)); i += 2; continue
                buf.append(ch); i += 1
            s = "".join(buf)
            if not csharp and out and out[-1][0] == "S":
                out[-1] = ("S", out[-1][1] + s)       # "a" "b" -> "ab"
            else:
                out.append(("S", s))
        elif c == "'":
            j = i + 1
            while src[j] != "'":
                j += 2 if src[j] == "\\" else 1
            out.append(("P", "'")); i = j + 1
        elif c.isspace():
            i += 1
        elif c.isalnum() or c == "_":
            m = re.match(r"\w+", src[i:])
            out.append(("W", m.group(0))); i += len(m.group(0))
        else:
            out.append(("P", c)); i += 1
    return out


def launcher_strings():
    """(key, English, Chinese) of class T's table: { "key", new[] { EN, ZH } }, a text possibly "a" + "b"."""
    src = open(LAUNCHER, encoding="utf-8-sig").read()
    a = src.index("static readonly Dictionary<string, string[]> S")
    b = src.index("public static string Get(", a)
    t = tokens(src[a:b], True)
    out, i = [], 0
    while i < len(t) - 6:
        if t[i] == ("P", "{") and t[i + 1][0] == "S" and t[i + 2] == ("P", ",") and t[i + 3] == ("W", "new"):
            key = t[i + 1][1]
            j = i + 4
            while t[j] != ("P", "{"):
                j += 1
            j += 1
            vals, cur = [], None
            while True:
                k, v = t[j]
                if k == "S":
                    cur = (cur or "") + v
                elif t[j] in (("P", ","), ("P", "}")):
                    vals.append(cur); cur = None
                    if t[j] == ("P", "}"):
                        break
                j += 1
            out.append((key, vals[0] or "", vals[1] if len(vals) > 1 else ""))
            i = j
        i += 1
    return out


def menu_strings():
    """English texts of the menu: a literal followed by its Chinese one ("en", "zh"), in every menu source."""
    out = []
    for path in MENU:
        if not os.path.exists(path):
            print("not found (its texts are left out): " + path)
            continue
        t = tokens(open(path, encoding="utf-8-sig").read(), False)
        for i in range(len(t) - 2):
            if t[i][0] == "S" and t[i + 1] == ("P", ",") and t[i + 2][0] == "S" and CJK.search(t[i + 2][1]) and not CJK.search(t[i][1]):
                out.append((os.path.basename(path), t[i][1], t[i + 2][1]))
    return out


def esc(s):
    return s.replace("\r\n", "\n").replace("\\", "\\\\").replace("\n", "\\n").replace("\t", "\\t")


def unesc(s):
    out, i = [], 0
    while i < len(s):
        if s[i] == "\\" and i + 1 < len(s):
            out.append({"n": "\n", "t": "\t", "\\": "\\"}.get(s[i + 1], "\\" + s[i + 1])); i += 2
        else:
            out.append(s[i]); i += 1
    return "".join(out)


def all_english():
    seen, rows = {}, []
    for key, en, zh in launcher_strings():
        e = en.replace("\r\n", "\n")
        if e.strip() and e not in seen:
            seen[e] = len(rows); rows.append((e, "launcher " + key))
    for f, en, zh in menu_strings():
        e = en.replace("\r\n", "\n")
        if e.strip() and e not in seen:
            seen[e] = len(rows); rows.append((e, "menu " + f))
    return rows


def read_lang(code):
    path = os.path.join(HERE, code + ".txt")
    pairs = {}
    if not os.path.exists(path):
        return pairs
    for ln, line in enumerate(open(path, encoding="utf-8-sig").read().split("\n"), 1):
        line = line.rstrip("\r")
        if not line or line.startswith("#"):
            continue
        if "\t" not in line:
            print("%s.txt:%d: no tab" % (code, ln)); continue
        en, tr = line.split("\t", 1)
        pairs[unesc(en)] = unesc(tr)
    return pairs


# A percent sign written after a number ("0 % is the left edge", "50 % die Mitte") is a percentage, not a printf
# placeholder with the space flag ("% i", "% d"): the texts are drawn unformatted, so only real placeholders count.
PH = re.compile(r"(?<![0-9] )%[-+ #0]*\d*(?:\.\d+)?(?:ll|l|h|z)?[sdiuxXfgcp%]|\{\d+(?::[^}]*)?\}")


def cmd_extract():
    rows = all_english()
    with open(os.path.join(HERE, "strings_en.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# Every English text of the launcher and the in-game menu (gen_lang.py extract): \"number<TAB>text\",\n"
                "# each after a comment naming where it is used. A translation is written as \"number<TAB>translation\"\n"
                "# lines in <code>.todo, then \"gen_lang.py merge <code>\" turns them into <code>.txt.\n")
        for n, (e, ctx) in enumerate(rows, 1):
            f.write("# %s\n%d\t%s\n" % (ctx, n, esc(e)))
    print("%d texts (%d launcher, %d menu-only), %d characters" % (
        len(rows), sum(1 for r in rows if r[1].startswith("launcher")), sum(1 for r in rows if r[1].startswith("menu")),
        sum(len(r[0]) for r in rows)))


def cmd_check():
    rows = all_english()
    eng = set(e for e, _ in rows)
    for code, _ in LANGS:
        p = read_lang(code)
        if not p:
            continue
        missing = [e for e in eng if e not in p or not p[e].strip()]
        stale = [e for e in p if e not in eng]
        bad = [e for e in p if e in eng and (PH.findall(e) != PH.findall(p[e]) or
               e[:1] == " " and p[e][:1] != " " or e[-1:] == " " and p[e][-1:] != " ")]
        print("%s: %d translated, %d missing, %d no longer used, %d placeholder differences" % (code, len(p) - len(stale), len(missing), len(stale), len(bad)))
        for e in bad[:20]:
            print("   placeholders: %r -> %r" % (e[:70], p[e][:70]))
        for e in missing[:8]:
            print("   missing: %r" % e[:80])


def c_lit(s):
    b = s.encode("utf-8")
    out = []
    for ch in s:
        if ch == "\\": out.append("\\\\")
        elif ch == '"': out.append('\\"')
        elif ch == "\n": out.append("\\n")
        elif ch == "\t": out.append("\\t")
        elif ch == "?": out.append("\\?")      # no trigraphs
        else: out.append(ch)
    return '"' + "".join(out) + '"'


def cmd_header():
    eng = set(e for e, _ in all_english())
    lines = ["/* gt5_lang_data.h: the in-game menu's translations, written by GT5/lang/gen_lang.py from GT5/lang/<code>.txt.",
             " * Don't edit: change the .txt and run \"python gen_lang.py header\". UTF-8. */",
             "#pragma once", "typedef struct gt5_lang_pair { const char* en; const char* tr; } gt5_lang_pair;", ""]
    table = []
    for code, name in LANGS:
        p = read_lang(code)
        p = {e: t for e, t in p.items() if t.strip() and e in eng}
        ident = "k_lang_" + code.replace("-", "_")
        lines.append("static const gt5_lang_pair %s[] = {" % ident)
        for e in sorted(p):
            lines.append("    { %s, %s }," % (c_lit(e), c_lit(p[e])))
        lines.append("    { 0, 0 }")
        lines.append("};")
        table.append('    { "%s", %s, %s, %d },' % (code, c_lit(name), ident, len(p)))
    lines += ["", "typedef struct gt5_lang_table { const char* code; const char* name; const gt5_lang_pair* pairs; int count; } gt5_lang_table;",
              "static const gt5_lang_table k_lang_tables[] = {"] + table + ["};", ""]
    open(HEADER, "w", encoding="utf-8", newline="\n").write("\n".join(lines))
    print("wrote %s (%s)" % (HEADER, ", ".join("%s %d" % (c, len(read_lang(c))) for c, _ in LANGS)))


def cmd_merge(code):
    """<code>.todo ("number<TAB>translation", numbers of strings_en.txt) -> added to <code>.txt."""
    num = {}
    for line in open(os.path.join(HERE, "strings_en.txt"), encoding="utf-8").read().split("\n"):
        if line and not line.startswith("#") and "\t" in line:
            n, e = line.split("\t", 1)
            num[n.strip()] = unesc(e)
    pairs = read_lang(code)
    added = 0
    for ln, line in enumerate(open(os.path.join(HERE, code + ".todo"), encoding="utf-8-sig").read().split("\n"), 1):
        line = line.rstrip("\r")
        if not line.strip() or line.startswith("#"):
            continue
        if "\t" not in line:
            print("%s.todo:%d: no tab" % (code, ln)); continue
        n, tr = line.split("\t", 1)
        if n.strip() not in num:
            print("%s.todo:%d: no text number %s" % (code, ln, n)); continue
        if tr.strip():
            e = num[n.strip()]
            # the spaces at either end are the English text's (", " joins items, " (not connected)" follows one)
            lead, trail = e[:len(e) - len(e.lstrip(" "))], e[len(e.rstrip(" ")):]
            pairs[e] = lead + unesc(tr.strip()) + trail; added += 1
    name = dict(LANGS).get(code, code)
    with open(os.path.join(HERE, code + ".txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# %s (%s): the launcher's and the in-game menu's texts. \"English<TAB>translation\"; see gen_lang.py.\n" % (name, code))
        order = [e for e, _ in all_english()]
        rank = {e: i for i, e in enumerate(order)}
        for e in sorted(pairs, key=lambda x: rank.get(x, 1 << 30)):
            f.write("%s\t%s\n" % (esc(e), esc(pairs[e])))
    print("%s: %d merged, %d in %s.txt" % (code, added, len(pairs), code))


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "extract"
    if cmd == "merge":
        cmd_merge(sys.argv[2])
    else:
        {"extract": cmd_extract, "check": cmd_check, "header": cmd_header}[cmd]()
