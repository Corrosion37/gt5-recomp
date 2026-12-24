#!/usr/bin/env python3
"""settings_inventory.py: every switch of GT5 Recomp (an environment variable: PS3_*, LD_*, GT5_*, PAD_*, ...),
where the code reads it and where a player can see it.

Reads only. Standard library only. For every switch it records:
  - where it is read (file:line, the call, how the value is parsed, the default in code: a guess from the
    call and the lines after it, marked "heuristic"), and where it is written (setenv, the settings registry);
  - the launcher (its rows are config/settings.toml's, its code share_docs/launcher/app/*.cs): page, row kind, values, the default the launcher writes,
    whether it is in Settings.Defaults (the keys it writes to settings.bat), greyed on Vulkan, hidden while idle;
  - the in-game F1 menu: the runtime's registry (runtime/settings/gt5_settings_table.h) and the rows the menu
    adds itself (GT5/src/menu/gt5_menu_ui.cpp): page, live or next start, shown as a row or not, the renderer
    calls that enable or hide it;
  - README (share_docs/README.md and its pages, share_docs/docs/*.md): table rows and other mentions;
  - play.bat (share_docs/GT5/play.bat is the one players get; GT5/play.bat is an old copy) and play.sh;
  - which renderer reads it (by the file it is read in: DirectX 12 files, Vulkan files, or code both use);
  - for every launcher and menu text of it: the five translations (GT5/lang/<code>.txt) and Chinese.

  python GT5/scripts/settings_inventory.py [--runtime DIR] [--playbat FILE] [--out DIR]

--runtime: the runtime checkout (ps3recomp with GT5's changes). Default: <dev>/runtime, else <dev>/../runtime.
  Never the old <dev>/ps3recomp working copy unless named here (it is thousands of lines behind).
--out: where settings_inventory.json and INVENTORY.md go (default: the current folder).
"""
import argparse
import datetime
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEV = os.path.dirname(os.path.dirname(HERE))          # GT5/scripts -> the dev tree
KEY_RE = re.compile(r"^[A-Z][A-Z0-9]*_[A-Z0-9_]*[A-Z0-9]$")
# Names that look like switches but are not ours: other programs' variables, folder names in the docs.
NOT_SWITCHES = {"LD_LIBRARY_PATH", "LD_PRELOAD", "PS3_GAME", "PS3_UPDATE", "GIT_ASK_YESNO", "GIT_TERMINAL_PROMPT",
                "USRDIR", "PROCESSOR_ARCHITECTURE", "PROCESSOR_ARCHITEW6432", "NUMBER_OF_PROCESSORS", "PROGRAMFILES", "LOCALAPPDATA", "USERPROFILE",
                "SYSTEMROOT", "WINDIR", "COMSPEC", "PROCESSOR_IDENTIFIER", "XDG_RUNTIME_DIR", "XDG_DATA_HOME",
                "GCM_INTERACTIVE"}
# F1 rows that act at once and are never saved: a row's key, not a switch.
ACTION_ROWS = {"GT5_FREECAM", "GT5_HUD_HIDDEN"}
LANGS = ["es", "pt-br", "fr", "it", "de", "ru"]

# Functions whose first argument is a switch's name and that read it.
READERS = {
    "getenv", "_wgetenv", "GetEnvironmentVariableA", "GetEnvironmentVariableW", "GetEnvironmentVariable",
    "gt5_setting_str", "gt5_setting_int", "gt5_setting_float", "gt5_setting_bool", "gt5_setting_is",
    "gt5_setting_stored", "gt5_setting_boot", "gt5_setting_pending_restart", "gt5_settings_on_change",
    "env_on", "env_str", "env_int", "env_or", "env_lookup_os", "vk_env_on", "null_env_on", "LD_DIAG_ENABLED",
    "ps3_stdio_env_ms", "gt5_cpu_env", "setting_number", "chase_share", "env_w",
}
WRITERS = {"setenv", "unsetenv", "_putenv_s", "set_env", "SetEnvironmentVariableA", "SetEnvironmentVariableW",
           "gt5_setting_set", "gt5_setting_set_int", "gt5_setting_set_number", "gt5_setting_reset"}
MENU_CALLS = {"gt5_setting_enable", "gt5_setting_hide", "gt5_setting_choice_enable", "gt5_setting_set_apply",
              "gt5_setting_choice_note", "gt5_settings_find", "gt5_setting_flags"}
# The second argument is the value used when the switch is not set.
DEFAULT_ARG = {"gt5_setting_int", "gt5_setting_float", "gt5_setting_bool", "env_int", "env_or", "null_env_on",
               "ps3_stdio_env_ms"}
PARSE_OF = {"gt5_setting_int": "int", "gt5_setting_float": "number", "gt5_setting_bool": "on/off",
            "gt5_setting_is": "equals", "gt5_setting_str": "text", "gt5_setting_stored": "text (stored)",
            "env_int": "int", "env_on": "on/off", "vk_env_on": "on/off", "null_env_on": "on/off",
            "LD_DIAG_ENABLED": "on/off", "ps3_stdio_env_ms": "int (ms)", "setting_number": "number",
            "chase_share": "percent", "env_str": "text", "env_or": "text"}

# ---- reading files ------------------------------------------------------------------------------------------


def read(path):
    with open(path, encoding="utf-8-sig", errors="replace") as f:
        return f.read()


def rel(path, root, tag):
    return tag + "/" + os.path.relpath(path, root).replace("\\", "/")


STRIP = re.compile(r'("(?:\\.|[^"\\\n])*")|(\'(?:\\.|[^\'\\\n])*\')|(/\*.*?\*/)|(//[^\n]*)', re.S)


def strip_comments(src):
    """C/C++/C# source with comments blanked (line numbers kept), strings left as they are."""
    def rep(m):
        if m.group(1) or m.group(2):
            return m.group(0)
        return "\n" * m.group(0).count("\n")
    return STRIP.sub(rep, src)


TOK = re.compile(r'''
 (?P<nl>\n)
|(?P<ws>[ \t\r\f\v]+)
|(?P<lc>//[^\n]*)
|(?P<bc>/\*.*?\*/)
|(?P<vs>@"(?:[^"]|"")*")
|(?P<s>(?:u8|u|U|L)?"(?:\\.|[^"\\\n])*")
|(?P<c>'(?:\\.|[^'\\\n])*')
|(?P<w>[A-Za-z_0-9]+(?:\.[A-Za-z_0-9]+)*)
|(?P<p>.)
''', re.S | re.X)
ESC = {"n": "\n", "r": "\r", "t": "\t", '"': '"', "'": "'", "\\": "\\", "0": "\0", "a": "\a", "b": "\b", "f": "\f",
       "v": "\v", "?": "?"}


def unquote(lit):
    if lit.startswith("@"):
        return lit[2:-1].replace('""', '"')
    lit = lit[lit.index('"') + 1:-1]
    out, i = [], 0
    while i < len(lit):
        c = lit[i]
        if c == "\\" and i + 1 < len(lit):
            e = lit[i + 1]
            if e == "u":
                out.append(chr(int(lit[i + 2:i + 6], 16))); i += 6; continue
            if e == "x":
                m = re.match(r"[0-9a-fA-F]{1,2}", lit[i + 2:])
                out.append(chr(int(m.group(0), 16))); i += 2 + len(m.group(0)); continue
            out.append(ESC.get(e, e)); i += 2; continue
        out.append(c); i += 1
    return "".join(out)


class Tok:
    __slots__ = ("k", "v", "line")

    def __init__(self, k, v, line):
        self.k, self.v, self.line = k, v, line

    def __eq__(self, other):
        return isinstance(other, tuple) and (self.k, self.v) == other

    def __repr__(self):
        return "%s:%r@%d" % (self.k, self.v, self.line)


def tokens(src, join_c_strings):
    """Tokens of C, C++ or C#: S = string (decoded), W = word or number (a.b kept as one), P = one character."""
    out, line = [], 1
    for m in TOK.finditer(src):
        kind = m.lastgroup
        text = m.group(0)
        if kind == "nl":
            line += 1; continue
        if kind in ("ws", "lc"):
            continue
        if kind == "bc":
            line += text.count("\n"); continue
        if kind in ("s", "vs"):
            v = unquote(text)
            if join_c_strings and out and out[-1].k == "S":
                out[-1].v += v
            else:
                out.append(Tok("S", v, line))
            line += text.count("\n")
            continue
        if kind == "c":
            out.append(Tok("C", text, line)); continue
        out.append(Tok("W" if kind == "w" else "P", text, line))
    return out


OPEN, CLOSE = {"{": "}", "(": ")", "[": "]"}, {"}", ")", "]"}


def group(toks, i):
    """toks[i] opens a bracket: (elements split at top-level commas, each a list of tokens, the index after it)."""
    want = OPEN[toks[i].v]
    elems, cur, depth, j = [], [], 0, i + 1
    while j < len(toks):
        t = toks[j]
        if t.k == "P" and t.v in OPEN:
            depth += 1
        elif t.k == "P" and t.v in CLOSE:
            if depth == 0:
                if cur or elems:
                    elems.append(cur)
                return elems, j + 1
            depth -= 1
        if depth == 0 and t.k == "P" and t.v == ",":
            elems.append(cur); cur = []
        else:
            cur.append(t)
        j += 1
    return elems, j


def strval(elem):
    """An element that is one string (or "a" + "b"): its text; NULL / null: None; else the tokens as text."""
    if not elem:
        return None
    if all(t.k == "S" or t == ("P", "+") for t in elem) and elem[0].k == "S":
        return "".join(t.v for t in elem if t.k == "S")
    if len(elem) == 1 and elem[0].k == "W" and elem[0].v in ("NULL", "null", "nullptr"):
        return None
    return " ".join(t.v for t in elem)


def num(elem):
    s = "".join(t.v for t in elem).rstrip("mMfF")
    try:
        return float(s) if "." in s else int(s)
    except ValueError:
        return s


# Simple #if / #else / #endif for the menu tables: known macros only, anything else counts as true.
KNOWN_MACROS = {"GT5_SHADERS_BG_DEFAULT": 1, "_WIN32": 1}


def preprocess(src):
    out, stack = [], []
    for line in src.split("\n"):
        s = line.strip()
        m = re.match(r"#\s*(if|ifdef|ifndef|elif|else|endif)\b\s*(.*)", s)
        if m:
            d, arg = m.group(1), m.group(2).split("/*")[0].split("//")[0].strip()
            if d in ("if", "ifdef", "ifndef"):
                neg = d == "ifndef" or arg.startswith("!")
                name = arg.lstrip("!").strip()
                val = bool(KNOWN_MACROS.get(name, 1)) if d == "if" else name in KNOWN_MACROS or name not in ("__APPLE__",)
                if neg:
                    val = not val
                stack.append([val, val])
            elif d == "else" and stack:
                stack[-1][0] = not stack[-1][1]
            elif d == "elif" and stack:
                stack[-1][0] = False if stack[-1][1] else True
            elif d == "endif" and stack:
                stack.pop()
            out.append("")
            continue
        out.append(line if all(f[0] for f in stack) else "")
    return "\n".join(out)


# ---- the code: who reads and writes each switch --------------------------------------------------------------

SKIP_DIRS = {"tests", "test", "third_party", "templates", "tools", "scratch", "docs", "wave", "packaging", "cmake",
             ".git", "build", "out", "generated", "deps", "android", "rpcs3_oracle"}
CODE_EXT = (".c", ".cc", ".cpp", ".h", ".hpp", ".inc")

# rsx_texpack.c (texture dumps and packs) is both renderers' since the mods overhaul: "common".
DX12_FILES = {"rsx_live_draw.c", "rsx_live_draw_config.c", "rsx_d3d12_backend.c", "rsx_upscale.c",
              "rsx_framegen.c", "rsx_smaa_none.c", "rsx_vertex_compact.c", "rsx_standin.c", "rsx_shader_prep.inc",
              "rsx_shader_found.inc", "rsx_standin_d3d12.inc", "rsx_draw_keep.inc", "rsx_draw_scene.inc", "gt5_smaa.cpp"}
VK_FILES = {"rsx_vulkan_backend.c", "rsx_vulkan_win32.c", "rsx_draw_engine.c", "rsx_shader_spirv.cpp", "gt5_menu_vk.cpp",
            "gt5_menu_vk_stub.c"}
OTHER_BACKEND = {"rsx_metal_backend.m", "rsx_shader_msl.cpp"}
# Switches a file both renderers use reads, but whose effect only one renderer draws (said in the code next to them).
RENDERER_FACTS = {
    # Vulkan reads it only as "frame generation on" (2 or more); the 3x and 4x are DirectX 12's
    "LD_FRAMEGEN_MULT": "dx12 only",
}


def renderer_of(relpath):
    name = relpath.rsplit("/", 1)[-1]
    if name in DX12_FILES or name.endswith("_dx12.cpp"):
        return "dx12"
    if name in VK_FILES:
        return "vulkan"
    if name in OTHER_BACKEND:
        return "other"
    return "common"


def role_of(relpath):
    """ui: the menu's own reads (to show a row); registry: the settings registry; else a consumer."""
    if relpath.endswith("/gt5_menu_ui.cpp"):
        return "ui"
    if relpath.endswith("/runtime/settings/gt5_settings_table.h"):
        return "registry"
    return "consumer"


def code_files(root, subdirs):
    for sub in subdirs:
        base = os.path.join(root, sub)
        if os.path.isfile(base):
            yield base; continue
        for dp, dns, fns in os.walk(base):
            dns[:] = [d for d in dns if d not in SKIP_DIRS and not d.startswith(".")]
            for fn in fns:
                if fn.endswith(CODE_EXT):
                    yield os.path.join(dp, fn)


CALL = re.compile(r'\b([A-Za-z_]\w*)\s*\(\s*(?:L|u8)?"([A-Z][A-Z0-9]*_[A-Z0-9_]*[A-Z0-9])"\s*(,\s*([^,)]*))?')
LIT = re.compile(r'"([A-Z][A-Z0-9]*_[A-Z0-9_]*[A-Z0-9])"')
CMP = re.compile(r'\b(?:strcmp|_stricmp|stricmp|strcasecmp|strncmp|_strnicmp|strncasecmp|strstr|gt5_setting_is)\s*\([^;]*?"([^"]*)"')


def parse_of(fn, window):
    if fn in PARSE_OF:
        return PARSE_OF[fn]
    w = window
    if re.search(r"\b(atoi|strtol|strtoul|strtoll|strtoull|_atoi64|sscanf)\s*\(", w):
        return "int"
    if re.search(r"\b(atof|strtod|strtof)\s*\(", w):
        return "number"
    if CMP.search(w):
        return "text compare"
    if re.search(r"\[0\]\s*[!=]=\s*'0'|\*\s*\w+\s*[!=]=\s*'0'", w):
        return "on unless 0"
    if re.search(r"\[0\]\s*==\s*'1'|\*\s*\w+\s*==\s*'1'", w):
        return "on when 1"
    return "set / not set"


def default_of(fn, arg, window):
    if fn in DEFAULT_ARG and arg:
        return arg.strip()
    m = re.search(r"\?\s*[^:;]*:\s*(-?[0-9][0-9.]*[uUlLfF]*)\s*[;)]", window)
    if m:
        return m.group(1)
    return None


def scan_code(files, root, tag, keys):
    for path in files:
        try:
            src = strip_comments(read(path))
        except OSError:
            continue
        rp = rel(path, root, tag)
        lines = src.split("\n")
        for n, line in enumerate(lines, 1):
            if '"' not in line:
                continue
            seen = set()
            for m in CALL.finditer(line):
                fn, key, arg = m.group(1), m.group(2), m.group(4)
                window = "\n".join(lines[n - 1:n + 3])
                k = keys.setdefault(key, new_key())
                seen.add(m.start(2))
                entry = {"at": "%s:%d" % (rp, n), "call": fn, "renderer": renderer_of(rp), "role": role_of(rp)}
                if fn in READERS:
                    entry["parse"] = parse_of(fn, window)
                    d = default_of(fn, arg, window)
                    if d is not None:
                        entry["default"] = d
                    vals = sorted(set(v for v in CMP.findall(window) if v and not KEY_RE.match(v)))
                    if vals:
                        entry["compares_with"] = vals
                    k["reads"].append(entry)
                elif fn in WRITERS:
                    k["writes"].append(entry)
                elif fn in MENU_CALLS:
                    k["menu_calls"].append(entry)
                else:
                    # passed to a helper of its own (eng_parse_hash_list("RSX_ENGINE_SKIP_FP", ...)): an indirect read
                    k["mentions"].append(entry)
            for m in LIT.finditer(line):
                if m.start(1) - 1 in seen or m.start(1) in seen:
                    continue
                # a key in a table or passed on (a whole string, so not a log text); in a file that acts on settings
                # it is most likely read through that table: an indirect read
                k = keys.setdefault(m.group(1), new_key())
                k["mentions"].append({"at": "%s:%d" % (rp, n), "call": "(literal)", "renderer": renderer_of(rp), "role": role_of(rp)})


def new_key():
    return {"reads": [], "writes": [], "menu_calls": [], "mentions": [], "launcher": {}, "menu": {}, "readme": {},
            "playbat": {}, "scripts": []}


# ---- the launcher -----------------------------------------------------------------------------------------------

def scan_launcher(folder, keys, tag_root):
    """The rows are the ones in settings.toml (settings_gen.py writes the launcher's table from it); the code is read for
    every other use of a switch and for the launcher's own environment."""
    import settings_gen as gen
    reg = gen.load()
    for s in gen.rows(reg, False):
        row = {"page": s["place"], "kind": s["kind"], "label": s["name"]}
        for key in {s["key"]} if s["key"] else {x.split("=")[0] for v in s["values"] for x in v["sets"]}:
            k = keys.setdefault(key, new_key())
            k["launcher"].setdefault("rows", []).append(row)
            if "!vulkan" in s["when"].split() or "dx12" in s["when"].split():
                k["launcher"]["greyed_on_vulkan"] = True        # (it isn't shown there)
    for f in sorted(os.listdir(folder)):
        if not f.endswith(".cs") or f in ("SettingsTable.cs", "Texts.cs", "Old.Text.cs"):
            continue
        path = os.path.join(folder, f)
        for n, line in enumerate(strip_comments(read(path)).split("\n"), 1):
            for m in re.finditer(r'\b(S\.Get|S\.Set|IsOn\(S\.Get|Environment\.GetEnvironmentVariable)\(\s*"([A-Z][A-Z0-9_]*[A-Z0-9])"', line):
                k = keys.setdefault(m.group(2), new_key())
                if m.group(1).startswith("Environment"):
                    k["reads"].append({"at": "%s:%d" % (rel(path, tag_root, "dev"), n), "call": "Environment.GetEnvironmentVariable",
                                       "parse": "text", "renderer": "launcher", "role": "consumer"})
                else:
                    k["launcher"].setdefault("uses", []).append("%s:%d %s" % (f, n, m.group(1)))


def string_array(src, name):
    m = re.search(r"\b%s\s*=\s*\{(.*?)\};" % re.escape(name), src, re.S)
    return re.findall(r'"([^"]*)"', m.group(1)) if m else []


# ---- the in-game menu -----------------------------------------------------------------------------------------

FIELDS = ["key", "type", "apply", "flags", "def", "on_value", "off_value", "num_min", "num_max", "num_step", "num_def",
          "choices", "n_choices"]
MACROS = {"LIVE": "GT5_APPLY_LIVE", "NEXT": "GT5_APPLY_RESTART", "L": "GT5_SF_LAUNCHER"}


def menu_choice_arrays(toks):
    out = {}
    for i, t in enumerate(toks):
        if t == ("W", "gt5_choice") and toks[i + 1].k == "W" and toks[i + 2] == ("P", "["):
            j = i + 3
            while toks[j] != ("P", "{"):
                j += 1
            elems, _ = group(toks, j)
            cs = []
            for e in elems:
                if e and e[0] == ("P", "{"):
                    sub, _ = group(e, 0)
                    cs.append({"value": strval(sub[0]) or "", "unavailable": "GT5_CF_UNAVAILABLE" in " ".join(x.v for x in sub[1])})
            out[toks[i + 1].v] = cs
    return out


def menu_defs(path, root, tag):
    src = preprocess(read(path))
    toks = tokens(src, True)
    arrays = menu_choice_arrays(toks)
    out = []
    for i in range(1, len(toks) - 2):
        if toks[i].k == "S" and toks[i + 1] == ("P", ",") and toks[i + 2].k == "W" and toks[i + 2].v.startswith("GT5_SET_") \
                and toks[i - 1] == ("P", "{"):
            elems, _ = group(toks, i - 1)
            if len(elems) < len(FIELDS):
                continue
            d = {}
            for f, e in zip(FIELDS, elems):
                if f in ("num_min", "num_max", "num_step", "num_def"):
                    d[f] = num(e)
                elif f in ("type", "apply", "flags", "choices", "n_choices"):
                    d[f] = " ".join(MACROS.get(x.v, x.v) for x in e)
                else:
                    d[f] = strval(e)
            d["at"] = "%s:%d" % (rel(path, root, tag), toks[i].line)
            d["choice_list"] = arrays.get(d["choices"], []) if d["choices"] not in ("NULL", "") else []
            out.append(d)
    return out


def scan_menu(rt_root, dev_root, keys):
    """The registry's table (made from GT5/config/settings.toml, whose names and places the rows get)."""
    import settings_gen as gen
    table = os.path.join(rt_root, "runtime", "settings", "gt5_settings_table.h")
    defs = menu_defs(table, rt_root, "runtime") if os.path.exists(table) else []
    listed = {}
    for r in gen.load()["setting"]:
        for key in [r.get("key", "")] + [x.split("=")[0] for v in r.get("values", []) for x in v["sets"]]:
            if key and (key not in listed or listed[key].get("place") == "none"):
                listed[key] = r
    for d in defs:
        k = keys.setdefault(d["key"], new_key())
        r = listed.get(d["key"], {})
        place = r.get("place", "none")
        row = {"at": d["at"], "source": "registry", "page": place.capitalize(), "type": d["type"].replace("GT5_SET_", "").lower(),
               "apply": "live" if "LIVE" in d["apply"] else "next start", "flags": d["flags"], "default": d["def"],
               "label": r.get("name", ""), "row": place != "none", "var": "k_defs"}
        if d["type"] == "GT5_SET_BOOL":
            row["on_value"] = d["on_value"]
        if d["type"] in ("GT5_SET_INT", "GT5_SET_FLOAT"):
            row.update({"min": d["num_min"], "max": d["num_max"], "step": d["num_step"], "num_default": d["num_def"], "unit": r.get("unit", "")})
        if d["choice_list"]:
            row["choices"] = d["choice_list"]
        if "dx12" in r.get("when", "").split():
            k["menu"]["hidden_on_vulkan"] = True
        k["menu"].setdefault("rows", []).append(row)
    # renderers' calls about rows: hidden on Vulkan, enabled by DirectX 12 / Vulkan
    vk = os.path.join(rt_root, "libs", "video", "rsx_vulkan_backend.c")
    if os.path.exists(vk):
        for key in string_array(strip_comments(read(vk)), "k_vk_menu_hidden[]"):
            keys.setdefault(key, new_key())["menu"]["hidden_on_vulkan"] = True
    return defs


# ---- README, play.bat, play.sh, scripts, translations ----------------------------------------------------------

TICK = re.compile(r"`([^`]+)`")
KEYTOK = re.compile(r"^([A-Z][A-Z0-9]*_[A-Z0-9_]*?)(\*|<[A-Za-z]+>[A-Z0-9_]*)?(?:=.*)?$")


def readme_keys(text):
    out = []
    for tok in TICK.findall(text):
        for part in re.split(r"\s*,\s*", tok):
            # `set "GT5_REC_KEY=F10"`, `export PS3_KEYS=...`, `$env:PS3_WHEEL="..."`: the name after the command
            part = re.sub(r'^(?:set\s+"?|export\s+|\$env:|echo\s+\'export\s+)', "", part.strip())
            m = KEYTOK.match(part.strip())
            if m:
                name = m.group(1) + (m.group(2) or "")
                if KEY_RE.match(name) or m.group(2):
                    out.append(name)
    return out


def scan_readme(path, keys, tag):
    patterns = {}
    section = ""
    for n, line in enumerate(read(path).split("\n"), 1):
        if line.startswith("#"):
            section = line.lstrip("#").strip()
        found = readme_keys(line)
        if not found:
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")] if line.startswith("|") else None
        first = set(readme_keys(cells[0])) if cells else set()
        for name in found:
            if "*" in name or "<" in name:
                patterns.setdefault(name, []).append("%s:%d" % (tag, n)); continue
            k = keys.setdefault(name, new_key())
            where = "%s:%d (%s)" % (tag, n, section)
            if name in first:
                k["readme"].setdefault("table_rows", []).append(where)
            else:
                k["readme"].setdefault("mentions", []).append(where)
    return patterns


def scan_playbat(path, keys, tag):
    if not os.path.exists(path):
        return
    for n, line in enumerate(read(path).split("\n"), 1):
        s = line.strip()
        rem = s.upper().startswith("REM ")
        for m in re.finditer(r'\bset\s+"?([A-Za-z][A-Za-z0-9_]*)=([^"]*)"?', s, re.I):
            key = m.group(1)
            if not KEY_RE.match(key):
                continue
            k = keys.setdefault(key, new_key())
            kind = "suggested (REM)" if rem else ("conditional" if re.match(r"(if|for)\b", s, re.I) or s.startswith("(") else "set")
            k["playbat"].setdefault(tag, []).append({"line": n, "value": m.group(2), "kind": kind})
        if not rem:
            for m in re.finditer(r"%([A-Z][A-Z0-9_]*[A-Z0-9])%", s):
                if KEY_RE.match(m.group(1)):
                    keys.setdefault(m.group(1), new_key())["playbat"].setdefault(tag + " reads", []).append(n)


def scan_shell(path, keys, tag):
    if not os.path.exists(path):
        return
    for n, line in enumerate(read(path).split("\n"), 1):
        s = line.strip()
        com = s.startswith("#")
        for m in re.finditer(r'\b(?:export\s+)?([A-Z][A-Z0-9_]*[A-Z0-9])=("[^"]*"|\S*)', s):
            if KEY_RE.match(m.group(1)):
                keys.setdefault(m.group(1), new_key())["playbat"].setdefault(tag, []).append(
                    {"line": n, "value": m.group(2).strip('"'), "kind": "suggested (#)" if com else "set"})
        if not com:
            for m in re.finditer(r"\$\{?([A-Z][A-Z0-9_]*[A-Z0-9])\b", s):
                if KEY_RE.match(m.group(1)):
                    keys.setdefault(m.group(1), new_key())["playbat"].setdefault(tag + " reads", []).append(n)


def scan_scripts(paths, root, keys):
    """$env:X (PowerShell), %X% (cmd), ${X} / $X (sh), $ENV{X} (CMake): "read" or "write" (an assignment)."""
    for path in paths:
        if not os.path.exists(path):
            continue
        rp = rel(path, root, "dev")
        for n, line in enumerate(read(path).split("\n"), 1):
            s = line.strip()
            if s.startswith(("#", "REM ", "rem ", "::")):
                continue
            for m in re.finditer(r"\$env:([A-Za-z][A-Za-z0-9_]*)|\$ENV\{([A-Za-z][A-Za-z0-9_]*)\}|%([A-Z][A-Z0-9_]*)%|\$\{?([A-Z][A-Z0-9_]*[A-Z0-9])\b|\bset\s+\"?([A-Z][A-Z0-9_]*[A-Z0-9])=", line):
                key = next(g for g in m.groups() if g)
                if not KEY_RE.match(key):
                    continue
                after = line[m.end():]
                kind = "write" if m.group(5) or re.match(r"\s*=(?!=)", after) else "read"
                keys.setdefault(key, new_key())["scripts"].append("%s:%d %s" % (rp, n, kind))


def read_lang(path):
    pairs = {}
    if not os.path.exists(path):
        return pairs
    for line in read(path).split("\n"):
        line = line.rstrip("\r")
        if not line or line.startswith("#") or "\t" not in line:
            continue
        en, tr = line.split("\t", 1)
        un = lambda s: s.replace("\\n", "\n").replace("\\t", "\t").replace("\\\\", "\\")
        if tr.strip():
            pairs[un(en)] = un(tr)
    return pairs


def needs_translation(text):
    return bool(text) and len(re.findall(r"[A-Za-z]{2,}", text)) > 0 and not re.match(
        r"^(DirectX 12|Vulkan|FXAA|SMAA|DLAA|MSAA \dx|NVIDIA DLSS|AMD FSR 3|Xbox|\d+p|[0-9 x()%:.°]+|[KMJL])$", text)


def check_translations(keys, langs):
    for key, k in keys.items():
        texts = []
        for row in k["menu"].get("rows", []):
            if row["row"] is False:
                continue
            texts += [("menu", row.get("label"), row.get("label_zh")), ("menu", row.get("help"), row.get("help_zh"))]
            for c in row.get("choices", []):
                texts.append(("menu", c.get("label"), c.get("label_zh") or ("(same)" if not needs_translation(c.get("label")) else None)))
        seen, missing, zh_missing = set(), {}, []
        for where, en, zh in texts:
            if not en or not needs_translation(en) or (where, en) in seen:
                continue
            seen.add((where, en))
            for code, pairs in langs.items():
                if en.replace("\r\n", "\n") not in pairs:
                    missing.setdefault(code, []).append(en)
            if zh is None or zh == "":
                zh_missing.append("%s: %s" % (where, en))
        if seen:
            k["translations"] = {"texts": len(set(e for _, e in seen)), "missing": {c: sorted(set(v)) for c, v in missing.items()},
                                 "zh_missing": sorted(set(zh_missing))}


# ---- summary --------------------------------------------------------------------------------------------------

def consumers_of(k):
    """Code that acts on the value: reader calls outside the menu's drawing and the registry, then keys named in a
    table of a file that acts on settings (indirect), then scripts that read it."""
    direct = [r for r in k["reads"] if r.get("role") == "consumer"]
    indirect = [] if direct else [dict(m, call=m["call"] if m["call"] != "(literal)" else "(table)")
                                  for m in k["mentions"] if m.get("role") == "consumer"]
    script = [{"at": s.rsplit(" ", 1)[0], "call": "(script)", "renderer": "script"} for s in k["scripts"] if s.endswith(" read")]
    return direct, indirect, script


def summarize(key, k):
    direct, indirect, script = consumers_of(k)
    consumers = direct + indirect
    launcher_own = any(u.split(" ", 1)[1].endswith("Get") for u in k["launcher"].get("uses", []))
    k["read_kind"] = "action row" if key in ACTION_ROWS else "direct" if direct else "table" if indirect else "script" if script else \
        "play.bat" if any(t.endswith("reads") for t in k["playbat"]) else "launcher" if launcher_own else "never"
    rends = sorted(set(r["renderer"] for r in consumers))
    if key in RENDERER_FACTS:
        k["renderers"] = RENDERER_FACTS[key]
    elif not consumers:
        k["renderers"] = "none"
    elif rends == ["dx12"]:
        k["renderers"] = "dx12 only"
    elif rends == ["vulkan"]:
        k["renderers"] = "vulkan only"
    elif "common" in rends or "launcher" in rends or ("dx12" in rends and "vulkan" in rends):
        k["renderers"] = "both" if ("dx12" in rends and "vulkan" in rends) or "common" in rends else ",".join(rends)
    else:
        k["renderers"] = ",".join(rends)
    shown = bool(k["launcher"].get("rows")) or any(r["row"] is True or isinstance(r["row"], str) for r in k["menu"].get("rows", []))
    doc = bool(k["readme"])
    pb = any(not t.endswith("reads") for t in k["playbat"])
    k["visibility"] = "player" if shown else ("documented" if doc or pb else "code only")
    k["prefix"] = key.split("_")[0]


def md_escape(s):
    return (s or "").replace("|", "\\|").replace("\n", " ")


def first(lst, n=1):
    return ", ".join(lst[:n]) + (" (+%d)" % (len(lst) - n) if len(lst) > n else "")


def write_md(keys, out, meta):
    L = []
    w = L.append
    w("# Settings inventory (made by GT5/scripts/settings_inventory.py)")
    w("")
    w("Made %s from:" % meta["when"])
    for s, p in meta["sources"].items():
        w("- %s: `%s`" % (s, p))
    w("")
    cnt = {}
    for k in keys.values():
        cnt[k["visibility"]] = cnt.get(k["visibility"], 0) + 1
    w("%d switches: %s." % (len(keys), ", ".join("%d %s" % (v, n) for n, v in sorted(cnt.items()))))
    w("")
    w("- **player**: a launcher row or an F1 menu row. **documented**: README or play.bat only. **code only**: read in")
    w("  code, shown and documented nowhere (mostly developer switches; other titles' switches of the upstream runtime too).")
    w("- **read** = consumers: code that acts on the value (the menu's own drawing code and the settings registry are not")
    w("  counted). Parse and default are a guess from the call and the next three lines (heuristic).")
    w("- **renderers**: by the file that reads it: `dx12 only` (rsx_live_draw.c and the files only it uses), `vulkan only`")
    w("  (rsx_vulkan_backend.c, rsx_draw_engine.c), `both` (read in code both use, or in both), `none` (not read).")
    w("- **F1**: page, live / next start, `no row` (kept and saved but not shown), `vk-hidden` (the Vulkan menu hides it).")
    w("- **launcher**: page and row kind, `grey-vk` (not shown while Vulkan is chosen).")
    w("- **tr**: launcher/F1 texts of the switch, and how many lack a translation (es, pt-br, fr, it, de, ru / Chinese).")
    w("")
    w("## Player-facing switches (launcher or F1 menu)")
    w("")
    w("| Switch | read (first) | parse / code default | launcher | F1 | README | play.bat | renderers | tr |")
    w("|---|---|---|---|---|---|---|---|---|")
    rows_player, rows_doc, rows_code = [], [], []
    for key in sorted(keys):
        k = keys[key]
        direct, indirect, script = consumers_of(k)
        cons = direct
        rd = first([r["at"] for r in direct]) if direct else first([r["at"] + " (table)" for r in indirect]) if indirect else \
            first([r["at"] + " (script)" for r in script]) if script else "play.bat" if k["read_kind"] == "play.bat" else \
            "launcher only" if k["read_kind"] == "launcher" else "action (not saved)" if k["read_kind"] == "action row" else "**never**"
        pd = "; ".join(sorted(set("%s%s" % (r.get("parse", "?"), (" =" + r["default"]) if r.get("default") else "") for r in cons)))[:80]
        la = k["launcher"]
        lrows = la.get("rows", [])
        lt = "; ".join("%s %s" % (r["page"], r["kind"]) for r in lrows)
        if la.get("greyed_on_vulkan"):
            lt += " grey-vk"
        mr = k["menu"].get("rows", [])
        mt = "; ".join("%s %s%s" % (r["page"], r["apply"], "" if r["row"] is True else (" no row" if r["row"] is False else " " + str(r["row"]))) for r in mr)
        if k["menu"].get("hidden_on_vulkan"):
            mt += " vk-hidden"
        rm = k["readme"]
        rt = ("table" if rm.get("table_rows") else "") + (" +%d" % len(rm.get("mentions", [])) if rm.get("mentions") else "")
        pb = k["playbat"]
        pt = "; ".join("%s %s" % (t.split("/")[-1], ",".join("%s=%s" % (e["kind"][:4], e["value"]) for e in v)) for t, v in pb.items() if not t.endswith("reads"))
        if any(t.endswith("reads") for t in pb):
            pt += " (read by script)"
        tr = k.get("translations")
        tt = ""
        if tr:
            miss = max([len(v) for v in tr["missing"].values()] + [0])
            tt = "%d/%d" % (miss, tr["texts"]) + ("/zh%d" % len(tr["zh_missing"]) if tr["zh_missing"] else "")
        line = "| `%s` | %s | %s | %s | %s | %s | %s | %s | %s |" % (key, rd, md_escape(pd), md_escape(lt), md_escape(mt), rt, md_escape(pt), k["renderers"], tt)
        if k["visibility"] == "player":
            rows_player.append(line)
        elif k["visibility"] == "documented":
            rows_doc.append(line)
        else:
            rows_code.append((key, rd, pd, k))
    L += rows_player
    w("")
    w("## Documented only (README or play.bat, no row)")
    w("")
    w("| Switch | read (first) | parse / code default | launcher | F1 | README | play.bat | renderers | tr |")
    w("|---|---|---|---|---|---|---|---|---|")
    L += rows_doc
    w("")
    w("## Code only, by prefix")
    w("")
    w("One line each: switch, first read, how many reads, parse / default. Writes (setenv) and mentions are in the JSON.")
    w("")
    by = {}
    for key, rd, pd, k in rows_code:
        by.setdefault(k["prefix"], []).append((key, rd, pd, k))
    for pfx in sorted(by, key=lambda p: (-len(by[p]), p)):
        w("### %s_ (%d)" % (pfx, len(by[pfx])))
        w("")
        for key, rd, pd, k in by[pfx]:
            n = len(consumers_of(k)[0])
            w("- `%s` %s%s%s" % (key, rd, (" (%d reads)" % n) if n > 1 else "", (" - " + pd) if pd else ""))
        w("")
    with open(os.path.join(out, "INVENTORY.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(L) + "\n")


def find_runtime(given=None):
    rt = given or next((p for p in (os.path.join(DEV, "runtime"), os.path.join(os.path.dirname(DEV), "runtime"))
                        if os.path.exists(os.path.join(p, "runtime", "settings", "gt5_settings_table.h"))), None)
    if not rt:
        sys.exit("no runtime checkout found: give --runtime (the runtime fork or a worktree of it, not <dev>/ps3recomp)")
    return os.path.abspath(rt)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--runtime")
    ap.add_argument("--playbat")
    ap.add_argument("--out", default=".")
    a = ap.parse_args()
    keys, patterns, meta = collect(a.runtime, a.playbat)
    os.makedirs(a.out, exist_ok=True)
    with open(os.path.join(a.out, "settings_inventory.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump({"meta": meta, "readme_patterns": patterns, "settings": keys}, f, indent=1, sort_keys=True, ensure_ascii=False)
    write_md(keys, a.out, meta)
    cnt = {}
    for k in keys.values():
        cnt[k["visibility"]] = cnt.get(k["visibility"], 0) + 1
    print("%d switches (%s) -> %s" % (len(keys), ", ".join("%d %s" % (v, n) for n, v in sorted(cnt.items())), os.path.abspath(a.out)))


def collect(runtime=None, playbat=None):
    """Every switch: {key: facts}, the README's wildcard rows, and where the facts came from."""
    rt = find_runtime(runtime)
    shipped = os.path.join(DEV, "share_docs", "GT5", "play.bat")
    playbat = playbat or (shipped if os.path.exists(shipped) else os.path.join(DEV, "GT5", "play.bat"))
    keys = {}
    scan_code(code_files(rt, ["libs", "runtime", "include"]), rt, "runtime", keys)
    # the files GT5's build takes from the runtime's test folders (the game's main: runtime/ppu/tests/boot_main.cpp)
    cm = read(os.path.join(DEV, "GT5", "CMakeLists.txt"))
    extra = sorted(set(f for f in re.findall(r"\$\{PS3RECOMP_DIR\}/([^\"\s)]+\.(?:cpp|cc|c))(?=[\"\s)])", cm) if "/tests/" in f))
    # ... and the .inc files those include from their own folder (freeze_report.inc in boot_main.cpp)
    for f in list(extra):
        fp = os.path.join(rt, f)
        if os.path.exists(fp):
            for inc in re.findall(r'^\s*#\s*include\s+"([^"/\\]+\.inc)"', read(fp), re.M):
                cand = os.path.dirname(f) + "/" + inc
                if cand not in extra and os.path.exists(os.path.join(rt, cand)):
                    extra.append(cand)
    scan_code([os.path.join(rt, f) for f in extra if os.path.exists(os.path.join(rt, f))], rt, "runtime", keys)
    scan_code(code_files(DEV, [os.path.join("GT5", "src"), os.path.join("GT5", "linux")]), DEV, "dev", keys)
    launcher = os.path.join(DEV, "share_docs", "launcher", "app")
    scan_launcher(launcher, keys, DEV)
    link = os.path.join(DEV, "share_docs", "launcher", "GT5Link.cs")
    if os.path.exists(link):
        for n, line in enumerate(strip_comments(read(link)).split("\n"), 1):
            for m in re.finditer(r'GetEnvironmentVariable\(\s*"([A-Z][A-Z0-9_]*)"', line):
                keys.setdefault(m.group(1), new_key())["reads"].append({"at": "dev/share_docs/launcher/GT5Link.cs:%d" % n,
                    "call": "Environment.GetEnvironmentVariable", "parse": "text", "renderer": "launcher", "role": "consumer"})
    scan_menu(rt, DEV, keys)
    readme = os.path.join(DEV, "share_docs", "README.md")
    patterns = scan_readme(readme, keys, "README.md")
    # the README's long parts are pages in share_docs/docs (the Switches table is docs/SETTINGS.md): a switch
    # named on one of them is documented just as on the front page
    docs = os.path.join(DEV, "share_docs", "docs")
    for f in sorted(os.listdir(docs)) if os.path.isdir(docs) else []:
        if f.endswith(".md"):
            for pat, where in scan_readme(os.path.join(docs, f), keys, "docs/" + f).items():
                patterns.setdefault(pat, []).extend(where)
    scan_playbat(playbat, keys, "play.bat")
    dev_bat = os.path.join(DEV, "GT5", "play.bat")
    if os.path.abspath(dev_bat) != os.path.abspath(playbat):
        scan_playbat(dev_bat, keys, "GT5/play.bat (old copy)")
    scan_shell(os.path.join(DEV, "GT5", "play.sh"), keys, "play.sh")
    scripts = [os.path.join(DEV, "share_docs", f) for f in os.listdir(os.path.join(DEV, "share_docs"))
               if f.endswith((".ps1", ".bat", ".sh")) and f != "play.bat"]
    scripts += [os.path.join(DEV, "share_docs", "launcher", "build-launcher.ps1"), os.path.join(DEV, "GT5", "CMakeLists.txt"),
                os.path.join(DEV, "GT5", "scripts", "build.cmd"), os.path.join(DEV, "GT5", "scripts", "build_run.ps1"),
                os.path.join(DEV, "ship.ps1")]
    scan_scripts(scripts, DEV, keys)
    langs = {c: read_lang(os.path.join(DEV, "GT5", "lang", c + ".txt")) for c in LANGS}
    check_translations(keys, langs)
    # keys only a wildcard README row names (PS3_COCKPIT_*) count as documented there
    for pat, where in patterns.items():
        rx = re.compile("^" + re.escape(pat).replace(r"\*", ".*").replace("<", "").replace(">", "") .replace("NAME", "[A-Z0-9_]+") + "$")
        for key, k in keys.items():
            if rx.match(key):
                k["readme"].setdefault("pattern_rows", []).append("%s %s" % (pat, where[0]))
    for key in list(keys):
        if not KEY_RE.match(key) or key in NOT_SWITCHES:
            del keys[key]; continue
        summarize(key, keys[key])
    meta = {"when": datetime.datetime.now().strftime("%Y-%m-%d %H:%M"),
            "sources": {"dev tree": DEV, "runtime": rt, "play.bat": playbat, "README": readme, "docs pages": docs,
                        "launcher": launcher}}
    return keys, patterns, meta


if __name__ == "__main__":
    main()
