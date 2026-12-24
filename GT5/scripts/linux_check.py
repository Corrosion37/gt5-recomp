#!/usr/bin/env python3
"""linux_check.py: the kinds of Linux build break seen so far, found without a Linux PC, a compiler or the game.

The Linux build (GT5/linux/CMakeLists.txt, setup.sh) is compiled only on players' PCs, so a release has gone out three
times with a Linux build that stopped at the link (GitHub #97, #112, v0.1.248). Each break was of a kind a script can
see in the sources. This one reads the dev tree and the runtime (ps3recomp with GT5's changes) and looks for:

  1. table   A function the generated name table asks for that the Linux build doesn't define. gen_hle_nids.py --all
             registers every non-static cell*/sys*/sce* definition in libs/*/<cell|sce|sys>*.c without reading #ifdef,
             so a helper defined only under `#ifdef _WIN32` breaks the Linux link (cellPad_pad_steer_* in #112,
             cellPad_kb_wheel_buttons in v0.1.248). Fix: give it a name without those prefixes, make it static, or add
             a stand-in in the #else.
  2. winonly A function only Windows code defines (a Windows-only file such as wheel_host_win.c's Windows half,
             gt5_governor.cpp, the F1 menu's files, or a `#ifdef _WIN32` block) that code the Linux build compiles calls.
  3. lists   A GT5/src/gt5_*.cpp the Windows list builds that the Linux list neither builds nor names as Windows-only
             (ship.ps1's $notOnLinux = GT5_WINDOWS_ONLY in GT5/linux/CMakeLists.txt; the two must be the same list),
             a source either list names that doesn't exist, and a file the Linux build needs that export_share.py's
             FILES list leaves out of the share repository (#97, v0.1.226).
  4. headers A Windows-only header (windows.h, d3d12.h, dinput.h ...) included, outside #ifdef _WIN32, by a file the
             Linux build compiles or by a header one of them includes.
  5. settings The Linux settings program's table (GT5/linux/settings_pages.json) is what linux_settings_gen.py makes
             from today's launcher and menu tables (skipped when either file is missing).
  6. menu    A row the in-game menu shows on Linux for a setting that does nothing there, or hides although it works
             (rsx_vulkan_backend.c, k_vk_menu_hidden).

  python GT5/scripts/linux_check.py [--runtime DIR] [--only table,winonly,...] [--verbose]

--runtime: the runtime checkout. Default: <dev>/runtime, <dev>/../runtime (a worktree pair), then the ps3recomp folder
setup.sh makes beside GT5 (a player's Linux clone). Reads only; standard library only; a few seconds.
Prints "linux_check: OK" and exits 0, or lists what it found, "linux_check: FAILED", exit 1. Exit 2: it couldn't run.

Which lines each platform compiles comes from a small preprocessor here: the platform macros are known (_WIN32 on
Windows, __linux__ on Linux), a file's own #define / #undef are followed (cellPad.c's PAD_BACKEND_XINPUT), and any
other switch counts as either way, so a line is "compiled" unless it is certainly left out.

What it can't see: anything that needs a compiler (a type error, a newer compiler's stricter rules as in #97's GCC 16
case, a missing #include that Windows gets through another header), macros set by -D in a CMake file, and calls made
through macros. GT5/linux/check_build.sh (the share repository's GitHub check on every push) compiles and links for
that, on Linux. Tests: GT5/scripts/test_linux_check.py.
"""
import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GT5 = os.path.dirname(HERE)
DEV = os.path.dirname(GT5)
sys.path.insert(0, HERE)

CHECKS = ("table", "winonly", "lists", "headers", "settings", "lift", "menu")
PLAT_WIN, PLAT_LIN = 0, 1

# ---- reading --------------------------------------------------------------------------------------------------------


def read(path):
    with open(path, encoding="utf-8-sig", errors="replace") as f:
        return f.read()


def rel(path, root):
    return os.path.relpath(path, root).replace("\\", "/")


_BLANK = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|/\*.*?\*/|//[^\n]*', re.S)


def blank(src):
    """Comments and string / character literals replaced by spaces; line breaks kept, so line numbers stay."""
    return _BLANK.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), src)


def blank_comments(src):
    """Only the comments replaced by spaces (string literals kept: an #include's "name")."""
    return _BLANK.sub(lambda m: m.group(0) if m.group(0)[0] in "\"'" else re.sub(r"[^\n]", " ", m.group(0)), src)


# ---- a small preprocessor: which lines each platform compiles -------------------------------------------------------
# Windows = clang-cl x64 (the Vulkan renderer possibly built in too); Linux = clang x86-64 with the Vulkan renderer, as
# GT5/linux/CMakeLists.txt configures it. Any other macro is "either way" unless the file itself #defines it (both
# branches of an #if that can go either way are followed, and a macro then has every value either branch gives it).
# Three-valued: 1, 0, or None (can't tell); a line is compiled unless it is certainly left out.
KNOWN = {
    "WHEEL_EVDEV": (0, 1), "PAD_DESKTOP": (1, 1),      # dinput_evdev.h; cellPad.c
    "_WIN32": (1, 0), "_WIN64": (1, 0), "_MSC_VER": (1, 0), "WIN32": (1, 0), "_M_X64": (1, 0), "_M_AMD64": (1, 0),
    "__MINGW32__": (0, 0), "__MINGW64__": (0, 0), "__CYGWIN__": (0, 0),
    "__linux__": (0, 1), "__linux": (0, 1), "linux": (0, 1), "__unix__": (0, 1), "__unix": (0, 1), "__gnu_linux__": (0, 1),
    "__APPLE__": (0, 0), "__MACH__": (0, 0), "__ANDROID__": (0, 0), "ANDROID": (0, 0), "__OBJC__": (0, 0),
    "__FreeBSD__": (0, 0), "__EMSCRIPTEN__": (0, 0), "__aarch64__": (0, 0), "_M_ARM64": (0, 0), "__arm__": (0, 0),
    "PS3RECOMP_RSX_VULKAN": (None, 1), "__x86_64__": (1, 1), "__clang__": (1, 1), "__GNUC__": (None, 1),
}
_TOK = re.compile(r"\s*(defined|0[xX][0-9A-Fa-f]+[uUlL]*|\d+[uUlL]*|\w+|&&|\|\||==|!=|<=|>=|<<|>>|[!()<>+\-*/%~&|^?:,])")


class _Expr:
    """#if expression evaluation, three-valued (None = can't tell)."""

    def __init__(self, text, val):
        self.t, self.i, self.val = [], 0, val
        pos = 0
        text = text.strip()
        while pos < len(text):
            m = _TOK.match(text, pos)
            if not m:
                raise ValueError(text)
            self.t.append(m.group(1))
            pos = m.end()

    def peek(self):
        return self.t[self.i] if self.i < len(self.t) else None

    def take(self):
        self.i += 1
        return self.t[self.i - 1]

    def run(self):
        v = self.cond()
        if self.i != len(self.t):
            raise ValueError("left over")
        return v

    def cond(self):
        c = self.orr()
        if self.peek() == "?":
            self.take()
            a = self.cond()
            if self.take() != ":":
                raise ValueError("?:")
            b = self.cond()
            return None if c is None else (a if c else b)
        return c

    def orr(self):
        v = self.andd()
        while self.peek() == "||":
            self.take()
            w = self.andd()
            v = 1 if (v or w) else (None if v is None or w is None else 0)
        return v

    def andd(self):
        v = self.bit()
        while self.peek() == "&&":
            self.take()
            w = self.bit()
            v = 0 if (v == 0 or w == 0) else (None if v is None or w is None else 1)
        return v

    def bit(self):
        v = self.cmp()
        while self.peek() in ("&", "|", "^"):
            op = self.take()
            w = self.cmp()
            v = None if v is None or w is None else {"&": v & w, "|": v | w, "^": v ^ w}[op]
        return v

    def cmp(self):
        v = self.add()
        while self.peek() in ("==", "!=", "<", ">", "<=", ">="):
            op = self.take()
            w = self.add()
            if v is None or w is None:
                v = None
            else:
                v = int({"==": v == w, "!=": v != w, "<": v < w, ">": v > w, "<=": v <= w, ">=": v >= w}[op])
        return v

    def add(self):
        v = self.mul()
        while self.peek() in ("+", "-", "<<", ">>"):
            op = self.take()
            w = self.mul()
            v = None if v is None or w is None else {"+": v + w, "-": v - w, "<<": v << w, ">>": v >> w}[op]
        return v

    def mul(self):
        v = self.unary()
        while self.peek() in ("*", "/", "%"):
            op = self.take()
            w = self.unary()
            if v is None or w is None or (op != "*" and w == 0):
                v = None
            else:
                v = {"*": v * w, "/": int(v / w), "%": v % w}[op]
        return v

    def unary(self):
        t = self.take()
        if t == "!":
            v = self.unary()
            return None if v is None else int(not v)
        if t == "-":
            v = self.unary()
            return None if v is None else -v
        if t == "~":
            v = self.unary()
            return None if v is None else ~v
        if t == "+":
            return self.unary()
        if t == "(":
            v = self.cond()
            if self.take() != ")":
                raise ValueError(")")
            return v
        if t == "defined":
            paren = self.peek() == "("
            if paren:
                self.take()
            name = self.take()
            if paren and self.take() != ")":
                raise ValueError("defined)")
            return self.val(name, True)
        if re.fullmatch(r"0[xX][0-9A-Fa-f]+[uUlL]*", t):
            return int(re.sub(r"[uUlL]", "", t), 16)
        if re.fullmatch(r"\d+[uUlL]*", t):
            return int(re.sub(r"[uUlL]", "", t), 8 if len(t) > 1 and t.startswith("0") and t.isdigit() else 10)
        if re.fullmatch(r"\w+", t):
            if self.peek() == "(":           # a function-like macro: can't tell
                depth = 0
                while self.i < len(self.t):
                    x = self.take()
                    depth += (x == "(") - (x == ")")
                    if depth == 0:
                        break
                return None
            return self.val(t, False)
        raise ValueError(t)


EXT = "ext"     # a macro this file hasn't touched on that way through it: KNOWN's value, else can't tell
UNDEF = "undef"  # #undef'd
TEXT = "text"    # #defined to something other than a plain number


def _macro_val(defs, plat, name, is_defined):
    outs = set()
    for v in defs.get(name, {EXT}):
        if v == EXT:
            k = KNOWN.get(name)
            kv = k[plat] if k is not None else None
            if kv is None:
                return None
            outs.add(int(bool(kv)) if is_defined else kv)
        elif v == UNDEF:
            outs.add(0)
        elif v == TEXT:
            if not is_defined:
                return None
            outs.add(1)
        else:
            outs.add(1 if is_defined else v)
    return outs.pop() if len(outs) == 1 else None


def _merge(states):
    out = {}
    names = set()
    for s in states:
        names |= set(s)
    for n in names:
        vals = set()
        for s in states:
            vals |= s.get(n, {EXT})
        out[n] = vals
    return out


def _define_value(body):
    body = body.split("//")[0].split("/*")[0].strip()
    if body == "":
        return 1
    m = re.fullmatch(r"\(?\s*(0[xX][0-9A-Fa-f]+|\d+)[uUlL]*\s*\)?", body)
    if m:
        return int(m.group(1), 0) if not m.group(1).isdigit() else int(m.group(1))
    return TEXT


def regions(path):
    """[(windows, linux)] per line (1-based; index 0 unused): False only where that platform certainly leaves it out."""
    try:
        lines = read(path).split("\n")
    except OSError:
        return [(True, True)]
    res = [(True, True)]
    # per platform: macros this file #defines (name -> set of values: an int, TEXT, UNDEF, EXT)
    state = [{}, {}]
    stack = []   # frames: per platform {entry, ends, taken, cur, else_seen}; cur = 1 / None / 0 for the branch now
    cont = ""

    def active(p):
        return all(f[p]["cur"] != 0 and f[p]["live"] for f in stack)

    def evaluate(expr, p):
        expr = blank(expr)
        try:
            return _Expr(expr, lambda n, d: _macro_val(state[p], p, n, d)).run()
        except (ValueError, IndexError):
            return None

    for raw in lines:
        line = cont + raw
        if line.rstrip().endswith("\\"):
            cont = line.rstrip()[:-1] + " "
            res.append(tuple(active(p) for p in range(2)))
            continue
        cont = ""
        m = re.match(r"\s*#\s*(if|ifdef|ifndef|elif|else|endif|define|undef)\b(.*)", line)
        if not m:
            res.append(tuple(active(p) for p in range(2)))
            continue
        d, arg = m.group(1), m.group(2)
        if d in ("define", "undef"):
            dm = re.match(r"\s*(\w+)(\()?(.*)", arg)
            if dm:
                for p in range(2):
                    # each branch of an #if works on its own copy of the macros (merged at its #endif), so inside a
                    # branch that may be taken a #define holds for that way through the file
                    if active(p):
                        state[p][dm.group(1)] = {UNDEF if d == "undef" else
                                                 (TEXT if dm.group(2) else _define_value(dm.group(3)))}
            res.append(tuple(active(p) for p in range(2)))
            continue
        if d in ("if", "ifdef", "ifndef"):
            frame = []
            for p in range(2):
                live = active(p)
                if d == "if":
                    v = evaluate(arg, p)
                else:
                    name = (arg.split() or [""])[0]
                    v = _macro_val(state[p], p, name, True)
                    if v is not None and d == "ifndef":
                        v = 1 - v
                frame.append({"entry": {k: set(s) for k, s in state[p].items()}, "ends": [], "taken": v == 1,
                              "cur": v, "live": live, "else": False})
            stack.append(frame)
        elif d in ("elif", "else") and stack:
            for p in range(2):
                f = stack[-1][p]
                if f["cur"] != 0:
                    f["ends"].append(state[p])
                state[p] = {k: set(s) for k, s in f["entry"].items()}
                if f["taken"]:
                    f["cur"] = 0
                else:
                    v = 1 if d == "else" else evaluate(arg, p)
                    f["cur"] = v
                    f["taken"] = v == 1
                if d == "else":
                    f["else"] = True
        elif d == "endif" and stack:
            frame = stack.pop()
            for p in range(2):
                f = frame[p]
                if f["cur"] != 0:
                    f["ends"].append(state[p])
                if not f["else"] and not f["taken"]:
                    f["ends"].append(f["entry"])
                state[p] = _merge(f["ends"]) if f["ends"] else f["entry"]
        res.append(tuple(active(p) for p in range(2)))
    return res


_REG = {}


def lines_on(path):
    if path not in _REG:
        _REG[path] = regions(path)
    return _REG[path]


def on_linux(path, line):
    reg = lines_on(path)
    return reg[line][PLAT_LIN] if 0 < line < len(reg) else True


def on_windows(path, line):
    reg = lines_on(path)
    return reg[line][PLAT_WIN] if 0 < line < len(reg) else True


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


# ---- where things are -----------------------------------------------------------------------------------------------


def find_runtime(given=None):
    cands = [given] if given else [os.path.join(DEV, "runtime"), os.path.join(os.path.dirname(DEV), "runtime"),
                                   os.path.join(DEV, "ps3recomp"), os.path.join(GT5, "deps", "ps3recomp")]
    for c in cands:
        if c and os.path.isfile(os.path.join(c, "tools", "gen_hle_nids.py")) and os.path.isdir(os.path.join(c, "libs")):
            return os.path.abspath(c)
    return None


def walk(root, sub, exts):
    out = []
    base = os.path.join(root, sub)
    for d, dirs, files in os.walk(base):
        dirs[:] = [x for x in dirs if x not in (".git", "build", "out")]
        for f in files:
            if f.endswith(exts):
                out.append(os.path.join(d, f))
    return sorted(out)


HLE_DIRS = ["system", "filesystem", "input", "audio", "video", "network", "spurs", "sync", "codec", "font", "misc",
            "hardware"]


def runtime_sources(rt):
    """The runtime's .c / .cpp files each build compiles: {path: (windows, linux)}. As the runtime's CMakeLists.txt
    globs them (libs/<dir>/**/*.c, runtime/diag, runtime/**, less tests, the PPU scaffold and spu_dispatch_mt.c), plus
    what GT5's two lists add (the scaffold, spu_dispatch_mt.c; the Vulkan backend: Linux always, Windows as a test)."""
    out = {}
    for d in HLE_DIRS + []:
        for p in walk(rt, os.path.join("libs", d), (".c",)):
            if "/tests/" not in rel(p, rt) + "/":
                out[p] = (True, True)
    for p in walk(rt, os.path.join("runtime", "diag"), (".c",)):
        out[p] = (True, True)
    for p in walk(rt, "runtime", (".c", ".cpp")):
        r = "/" + rel(p, rt)
        if re.search(r"/tests/|/runtime/ppu/|/runtime/host/|/spu_dispatch_mt\.c$", r):
            continue
        out[p] = (True, True)
    for f in ("libs/video/rsx_vulkan_backend.c", "libs/video/rsx_shader_spirv.cpp", "libs/video/rsx_shader_msl.cpp",
              "runtime/spu/spu_dispatch_mt.c", "runtime/ppu/tests/boot_main.cpp", "runtime/ppu/ppu_loader.cpp",
              "runtime/ppu/ppu_hle.cpp", "runtime/ppu/ppu_fs.cpp", "runtime/ppu/ppu_sysprx.cpp"):
        p = os.path.join(rt, f)
        if os.path.exists(p):
            out[p] = (True, True)
    for p in walk(rt, os.path.join("third_party", "at3_standalone"), (".cpp",)):
        out[p] = (True, True)
    return out


SRC_RE = re.compile(r"\bsrc/([A-Za-z0-9_/]+\.(?:cpp|cc|c))\b")


def cmake_names(text):
    """src/ files a CMake file names outside comments and message() / option() descriptions."""
    names = set()
    for line in text.splitlines():
        s = line.split("#", 1)[0]
        if re.match(r"\s*(option|message)\s*\(", s, re.I):
            continue
        names.update(SRC_RE.findall(s))
    return names


def gt5_sources():
    """GT5's own .c / .cpp files each build compiles: {path: (windows, linux)}. Linux: every src/ file GT5/linux/
    CMakeLists.txt names (its two off-unless-asked options included, as check_build.sh builds them), its own folder's
    .c files; the SPU natives are left out (only a player's game brings them, and the Linux list adds them the way the
    Windows one does)."""
    win = cmake_names(read(os.path.join(GT5, "CMakeLists.txt")))
    lin = cmake_names(read(os.path.join(GT5, "linux", "CMakeLists.txt")))
    out = {}
    for f in sorted(win | lin):
        if f.startswith(("gen/", "native/")):
            continue
        p = os.path.join(GT5, "src", f)
        out[p] = (f in win, f in lin)
    for p in walk(GT5, "linux", (".c", ".cpp")):
        out[p] = (False, True)
    return out


# ---- 1. the generated name table ------------------------------------------------------------------------------------

# A copy of gen_hle_nids.py's pattern and file choice; the script's own pattern is used when its text can be read
# (it is never imported or run here: lift_stamp.py fingerprints the runtime's tools).
HLE_DEF = r"^(?!static)[A-Za-z_][\w \t\*]*?\b(_?(?:cell|sys|sce|_sys)\w+)\s*\([^;]*?\)\s*\{"


def hle_pattern(rt):
    try:
        src = read(os.path.join(rt, "tools", "gen_hle_nids.py"))
    except OSError:
        return re.compile(HLE_DEF, re.M), "built-in copy"
    m = re.search(r'DEF_RE\s*=\s*re\.compile\(\s*r"((?:[^"\\]|\\.)*)"\s*,\s*re\.M\s*\)', src)
    if not m:
        return re.compile(HLE_DEF, re.M), "built-in copy (gen_hle_nids.py's DEF_RE not found: compare by hand)"
    return re.compile(m.group(1), re.M), "gen_hle_nids.py's own"


def hle_files(rt):
    out = []
    for d in HLE_DIRS:
        for p in sorted(os.listdir(os.path.join(rt, "libs", d))) if os.path.isdir(os.path.join(rt, "libs", d)) else []:
            if p.endswith(".c") and re.match(r"^(cell|sce|sys)", p) and not re.match(r"^(test_|validate_)", p):
                out.append(os.path.join(rt, "libs", d, p))
    return out


def defs_in(path, text_blank, pattern):
    """[(name, line)] of definitions matching pattern in comment-blanked text."""
    return [(m.group(1), line_of(text_blank, m.start(1))) for m in pattern.finditer(text_blank)]


# Any non-static function definition starting at the line's first column (the house style of the runtime and src/):
# its name. C++ member definitions (Class::name) and keywords are left out.
FN_DEF = re.compile(r"^(?!static\b|extern\b|typedef\b|return\b|else\b|#)[A-Za-z_][\w:<>,\*& \t]*?[\s\*&](~?[A-Za-z_]\w*)"
                    r"\s*\((?:[^;{}()]|\([^;{}()]*\))*\)\s*(?:const\s*)?(?:noexcept\s*)?(?:override\s*)?\{", re.M)
KEYWORDS = {"if", "for", "while", "switch", "return", "sizeof", "else", "do", "case", "defined", "catch"}


_SCOPES = {}


def scopes(path, b):
    """Per line (1-based): (depth, internal, namespace). depth = braces open at the line's start that are neither
    extern "C" nor a namespace's (0 = file scope); internal = inside an anonymous namespace (names there are the
    file's own); namespace = the named namespaces around it, "a::b" ("" = none)."""
    if path in _SCOPES:
        return _SCOPES[path]
    out = [(0, False, "")]
    stack = []        # ("ns", name), ("anon", ""), ("ext", ""), ("blk", "")
    last = 0          # where the text that leads up to the next brace starts

    def state():
        return (sum(1 for k, _ in stack if k == "blk"), any(k == "anon" for k, _ in stack),
                "::".join(n for k, n in stack if k == "ns"))

    line_start_state = state()
    for i, ch in enumerate(b):
        if ch == "\n":
            out.append(line_start_state)
            line_start_state = state()
            continue
        if ch == "{":
            lead = b[last:i]
            m = re.search(r"\bnamespace\s+(\w+(?:\s*::\s*\w+)*)\s*$", lead)
            if re.search(r"\bnamespace\s*$", lead):
                stack.append(("anon", ""))
            elif m:
                stack.append(("ns", re.sub(r"\s+", "", m.group(1))))
            elif re.search(r"\bextern\s*$", lead):
                stack.append(("ext", ""))
            else:
                stack.append(("blk", ""))
            last = i + 1
        elif ch == "}":
            if stack:
                stack.pop()
            last = i + 1
        elif ch == ";":
            last = i + 1
    out.append(line_start_state)
    _SCOPES[path] = out
    return out


def qual(ns, name):
    return ns + "::" + name if ns else name


def all_defs(paths, active_on):
    """{name: [(path, line)]} of non-static definitions at file scope, outside anonymous namespaces, on lines
    `active_on` (PLAT_WIN / PLAT_LIN) compiles: the functions other files can call."""
    out = {}
    for p in paths:
        try:
            b = blank(read(p))
        except OSError:
            continue
        sc = scopes(p, b)
        for m in FN_DEF.finditer(b):
            name = m.group(1)
            if name in KEYWORDS or "::" in b[m.start():m.start(1)]:
                continue
            ln = line_of(b, m.start(1))
            depth, internal, ns = sc[ln] if ln < len(sc) else (0, False, "")
            if depth or internal:
                continue
            ok = on_linux(p, ln) if active_on == PLAT_LIN else on_windows(p, ln)
            if ok:
                out.setdefault(qual(ns, name), []).append((p, ln))
    return out


def check_table(rt, lin_files, say):
    pat, how = hle_pattern(rt)
    say("table: gen_hle_nids.py --all's pattern: %s" % how)
    lin_defs = None
    bad = []
    n = 0
    for p in hle_files(rt):
        raw = read(p)
        b = blank(raw)
        real = {}
        for name, ln in defs_in(p, b, pat):
            if on_linux(p, ln):
                real.setdefault(name, ln)
        for m in pat.finditer(raw):
            name = m.group(1)
            n += 1
            if name in real:
                continue
            if lin_defs is None:     # the whole Linux build's definitions, only when needed
                lin_defs = all_defs(lin_files, PLAT_LIN)
            if name in lin_defs:
                continue
            bad.append("%s:%d: %s is put in the name table (gen_hle_nids.py --all), but the Linux build has no "
                       "definition of it: the Linux link stops there (as #112 and v0.1.248). Name it without the "
                       "cell/sys/sce prefix, make it static, or add a stand-in for Linux in the #else."
                       % (rel(p, rt), line_of(raw, m.start(1)), name))
    say("table: %d registered name(s) in %d file(s) looked at" % (n, len(hle_files(rt))))
    return bad


# ---- 2. Windows-only definitions that Linux code calls ------------------------------------------------------------

DECL_LINE = re.compile(r"^\s*(?:extern\s+(?:\"C\"\s+)?)?[A-Za-z_][\w\s\*&:<>,]*?\b%s\s*\([^;{}]*\)\s*;")


def check_winonly(all_files, say, verbose):
    win_files = [p for p, (w, l) in all_files.items() if w]
    lin_files = [p for p, (w, l) in all_files.items() if l]
    lin_set = set(lin_files)
    win_defs = all_defs(win_files, PLAT_WIN)
    lin_defs = all_defs(lin_files, PLAT_LIN)
    # Weak or inline stand-ins in headers count as definitions too (gt5_menu.h style stubs): the headers the Linux build
    # can include.
    only = {}
    for name, where in win_defs.items():
        if name in lin_defs or len(name.rsplit("::", 1)[-1]) < 4:
            continue
        w2 = [(p, ln) for p, ln in where if p not in lin_set or not on_linux(p, ln)]
        if w2:
            only[name] = w2
    if not only:
        say("winonly: no function only the Windows build defines")
        return []
    # by the name as written in a call (C++ functions of a named namespace are kept as "ns::name")
    tails = {}
    for full in only:
        tails.setdefault(full.rsplit("::", 1)[-1], []).append(full)
    big = re.compile(r"\b(" + "|".join(sorted(map(re.escape, tails), key=len, reverse=True)) + r")\b(?!\s*::)")

    def file_scope_decls(path, b):
        """The qualified names of `only` that this file declares at file scope (a prototype), where Linux compiles."""
        sc = scopes(path, b)
        found = set()
        for i, line in enumerate(b.split("\n"), 1):
            for m in big.finditer(line):
                if (on_linux(path, i) and sc[i][0] == 0 and not re.match(r"\s*static\b", line)
                        and re.match(DECL_LINE.pattern % re.escape(m.group(1)), line)):
                    found.add(qual(sc[i][2], m.group(1)))
        return found & set(only)

    # Only a function the Linux code can see a declaration of can be called by it (C++ files' file-local helpers with
    # common names stay out): a prototype at file scope in a header on a line Linux compiles, or in the calling file.
    hdr_decl = set()
    for root, sub in ((_ROOTS["runtime"], "include"), (_ROOTS["runtime"], "libs"), (_ROOTS["runtime"], "runtime"),
                      (GT5, "src")):
        for h in walk(root, sub, (".h", ".hpp")):
            hdr_decl |= file_scope_decls(h, blank(read(h)))
    say("winonly: %d function(s) only the Windows build defines, %d of them declared at file scope in a header"
        % (len(only), len(hdr_decl)))
    bad, seen = [], set()
    for p in lin_files:
        try:
            b = blank(read(p))
        except OSError:
            continue
        lines = b.split("\n")
        sc = scopes(p, b)
        visible = hdr_decl | file_scope_decls(p, b)
        # the file's own function of that name (static, in an anonymous namespace, a class's) is what it calls
        own_def = set(m.group(1) for m in re.finditer(r"\b(\w+)\s*\((?:[^;{}()]|\([^;{}()]*\))*\)\s*(?:const\s*)?\{", b)
                      if m.group(1) in tails)
        own_def |= set(m.group(1) for m in re.finditer(r"^\s*static\b[^;{}=]*?\b(\w+)\s*\([^;{}]*\)\s*;", b, re.M)
                       if m.group(1) in tails)
        using = set(re.findall(r"\busing\s+namespace\s+(\w+(?:::\w+)*)\s*;", b))
        for i, line in enumerate(lines, 1):
            for m in big.finditer(line):
                tail = m.group(1)
                if not on_linux(p, i) or tail in own_def:
                    continue
                before = line[:m.start()].rstrip()
                qm = re.search(r"((?:\w+\s*::\s*)+)$", before)
                written_ns = re.sub(r"\s+", "", qm.group(1))[:-2] if qm else None
                name = None
                for full in tails[tail]:
                    ns = full[:-len(tail) - 2] if "::" in full else ""
                    if written_ns is not None:
                        ok = written_ns == ns or written_ns.endswith("::" + ns) if ns else False
                    else:
                        ok = (not ns) or ns == sc[i][2] or ns in using
                    if ok and full in visible:
                        name = full
                        break
                if name is None:
                    continue
                # a declaration is no use of it; a member / field of the same name neither
                if re.match(DECL_LINE.pattern % re.escape(tail), line):
                    continue
                if before.endswith((".", "->")) or re.search(r"\b(struct|enum|union|class)\s*$", before):
                    continue
                after = line[m.end():].lstrip()
                if not after.startswith("(") and not before.endswith("&") and not re.match(r"[,)};=]", after):
                    continue
                key = (p, name)
                if key in seen:
                    continue
                seen.add(key)
                wp, wl = only[name][0]
                bad.append("%s:%d: calls %s, which only the Windows build defines (%s:%d): the Linux link stops there. "
                           "Give Linux its own definition (or a stand-in), or keep the call inside #ifdef _WIN32."
                           % (relp(p), i, name, relp(wp), wl))
    if verbose:
        for name in sorted(only):
            say("  windows-only: %s (%s:%d)" % (name, relp(only[name][0][0]), only[name][0][1]))
    return bad


_ROOTS = {}


def relp(p):
    for tag, root in _ROOTS.items():
        try:
            r = os.path.relpath(p, root)
        except ValueError:
            continue
        if not r.startswith(".."):
            return (tag + "/" if tag else "") + r.replace("\\", "/")
    return p.replace("\\", "/")


# ---- 3. source lists ------------------------------------------------------------------------------------------------


def ps_list(text, var):
    m = re.search(r"^\$%s\s*=\s*@\(([^)]*)\)" % re.escape(var), text, re.M)
    return set(a or b for a, b in re.findall(r'"([^"]+)"|\'([^\']+)\'', m.group(1))) if m else None


def check_lists(say):
    bad = []
    win_t = read(os.path.join(GT5, "CMakeLists.txt"))
    lin_t = read(os.path.join(GT5, "linux", "CMakeLists.txt"))
    win, lin = cmake_names(win_t), cmake_names(lin_t)
    m = re.search(r"set\(GT5_WINDOWS_ONLY\s+([^)]*)\)", lin_t)
    cm_only = set(m.group(1).split()) if m else None
    ship = os.path.join(DEV, "ship.ps1")
    not_on = ps_list(read(ship), "notOnLinux") if os.path.exists(ship) else None
    if cm_only is None:
        bad.append("GT5/linux/CMakeLists.txt: no set(GT5_WINDOWS_ONLY ...) list found")
        cm_only = set()
    if not_on is not None and not_on != cm_only:
        bad.append("ship.ps1's $notOnLinux and GT5/linux/CMakeLists.txt's GT5_WINDOWS_ONLY differ (%s): they are the "
                   "same list, make them so" % ", ".join(sorted(not_on ^ cm_only)))
    exempt = cm_only | (not_on or set())
    gt5cpp = sorted(f for f in win if re.fullmatch(r"gt5_\w+\.cpp", f))
    for f in gt5cpp:
        if f not in lin and f not in exempt:
            bad.append("GT5/CMakeLists.txt builds src/%s, which GT5/linux/CMakeLists.txt neither builds nor names as "
                       "Windows-only (GT5_WINDOWS_ONLY there, $notOnLinux in ship.ps1): add it to one of them (#97)" % f)
    for f in sorted(exempt):
        if f in lin:
            bad.append("src/%s is named Windows-only (GT5_WINDOWS_ONLY / $notOnLinux) but GT5/linux/CMakeLists.txt "
                       "builds it too: take it off the Windows-only list" % f)
    for f in sorted(win | lin):
        if f.startswith("gen/"):
            continue
        if not os.path.exists(os.path.join(GT5, "src", f)):
            which = " and ".join(n for n, s in (("GT5/CMakeLists.txt", win), ("GT5/linux/CMakeLists.txt", lin)) if f in s)
            bad.append("%s names src/%s, which doesn't exist" % (which, f))
    # every hand-written src/ file and GT5/linux file of the Linux build must reach the share repository
    exp = os.path.join(DEV, "export_share.py")
    if os.path.exists(exp):
        files = set(re.findall(r'"([^"\s]+\.[A-Za-z0-9]+)"', read(exp).split("PY_HEADER")[0]))
        need = set("src/" + f for f in lin if not f.startswith(("gen/", "native/")))
        for p in walk(GT5, "linux", (".c", ".cpp", ".h", ".sh", ".txt", ".py", ".json")):
            r = rel(p, GT5)
            if re.search(r"(^|/)(build|build-[^/]*|cbtest)/", r):
                continue
            need.add(r)
        for r in sorted(need):
            if r not in files and os.path.exists(os.path.join(GT5, r)):
                bad.append("GT5/%s is part of the Linux build but export_share.py's FILES leaves it out of the share "
                           "repository: players' Linux builds would miss it" % r)
    say("lists: %d src/gt5_*.cpp in the Windows list, %d src files in the Linux list, %d named Windows-only"
        % (len(gt5cpp), len(lin), len(exempt)))
    return bad


# ---- 4. Windows-only headers ----------------------------------------------------------------------------------------

WIN_HEADERS = {
    "windows.h", "winsock2.h", "ws2tcpip.h", "mswsock.h", "iphlpapi.h", "d3d12.h", "d3d11.h", "d3dx12.h", "dxgi.h",
    "dxgi1_2.h", "dxgi1_4.h", "dxgi1_5.h", "dxgi1_6.h", "d3dcompiler.h", "dxcapi.h", "dinput.h", "xinput.h",
    "mmsystem.h", "mmdeviceapi.h", "audioclient.h", "audiopolicy.h", "endpointvolume.h", "functiondiscoverykeys_devpkey.h",
    "shlobj.h", "shellapi.h", "shlwapi.h", "psapi.h", "dbghelp.h", "tlhelp32.h", "intrin.h", "conio.h", "direct.h",
    "io.h", "process.h", "wincrypt.h", "bcrypt.h", "objbase.h", "combaseapi.h", "comdef.h", "wrl.h", "wrl/client.h",
    "versionhelpers.h", "winternl.h", "timeapi.h", "avrt.h", "hidsdi.h", "hidusage.h", "setupapi.h", "dwmapi.h",
    "sapi.h", "sphelper.h", "powrprof.h", "wtypes.h", "tchar.h", "winbase.h", "winuser.h", "sysinfoapi.h",
    "processthreadsapi.h", "synchapi.h", "winreg.h", "commctrl.h", "commdlg.h", "shobjidl.h", "propvarutil.h",
    "initguid.h", "ks.h", "ksmedia.h", "mfapi.h", "mfidl.h", "mfreadwrite.h", "wbemidl.h", "oleauto.h", "unknwn.h",
    "windowsx.h", "winioctl.h", "crtdbg.h",
}
INC_RE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.M)


def check_headers(all_files, rt, say):
    lin_files = [p for p, (w, l) in all_files.items() if l]
    # headers by name, in the trees the Linux build's include paths reach
    hdr = {}
    for root, sub in ((rt, "include"), (rt, "libs"), (rt, "runtime"), (GT5, "src"), (GT5, "linux")):
        for p in walk(root, sub, (".h", ".hpp", ".inc")):
            hdr.setdefault(os.path.basename(p), []).append(p)
    bad, done, queue = [], set(), [(p, None) for p in lin_files]
    while queue:
        p, via = queue.pop()
        if p in done:
            continue
        done.add(p)
        try:
            raw = read(p)
        except OSError:
            continue
        b = blank_comments(raw)
        for m in INC_RE.finditer(b):
            ln = line_of(b, m.start(2))
            if not on_linux(p, ln):
                continue
            name = m.group(2).strip().replace("\\", "/")
            low = name.lower()
            if low in WIN_HEADERS or low.rsplit("/", 1)[-1] in ("windows.h",):
                bad.append("%s:%d: #include <%s>, a Windows-only header, where the Linux build compiles it%s: put it "
                           "inside #ifdef _WIN32" % (relp(p), ln, name, (" (included from %s)" % relp(via)) if via else ""))
                continue
            if m.group(1) == '"':
                base = os.path.basename(name)
                cand = [c for c in hdr.get(base, []) if c.replace("\\", "/").endswith(name)] or hdr.get(base, [])
                local = os.path.normpath(os.path.join(os.path.dirname(p), name))
                if os.path.exists(local):
                    cand = [local]
                for c in cand[:1]:
                    queue.append((c, via or p))
    say("headers: %d file(s) the Linux build compiles or includes looked at" % len(done))
    return bad


# ---- 5. the Linux settings program's table ---------------------------------------------------------------------------


def check_settings(rt, say):
    gen = os.path.join(HERE, "linux_settings_gen.py")
    table = os.path.join(GT5, "linux", "settings_pages.json")
    if not (os.path.exists(gen) and os.path.exists(table)):
        say("settings: no linux_settings_gen.py / GT5/linux/settings_pages.json here: skipped")
        return []
    import linux_settings_gen as lsg  # noqa: E402
    if not os.path.exists(os.path.join(GT5, "config", "settings.toml")):
        say("settings: no GT5/config/settings.toml here: skipped")
        return []
    stale = lsg.check(rt)
    say("settings: GT5/linux/settings_pages.json %s" % ("is out of date" if stale else "is current"))
    return ["GT5/linux/settings_pages.json is not what today's list of settings makes (%s): run python "
            "GT5/scripts/linux_settings_gen.py and commit it" % stale] if stale else []


LIFT_TOOLS = os.path.join("scripts", "lift_tools.txt")


def lift_tools(rt):
    """{file: sha1} of what lift_stamp.py counts, less this copy's game and mods: any change makes every player's PC
    translate the whole game again (10 minutes and more), also a test script that only happens to lie in tools/."""
    import hashlib
    import lift_stamp
    files = [("tools/" + n, os.path.join(rt, "tools", n)) for n in sorted(os.listdir(os.path.join(rt, "tools"))) if n.endswith(".py")]
    files += [("scripts/" + n, os.path.join(GT5, "scripts", n)) for n in lift_stamp.SCRIPTS]
    return {n: hashlib.sha1(open(p, "rb").read().replace(b"\r\n", b"\n")).hexdigest() for n, p in files if os.path.exists(p)}


def check_lift(rt, say):
    """What the lift is made with is what the last release had (GT5/scripts/lift_tools.txt; linux_check.py --write-lift
    when it is meant to change)."""
    known = os.path.join(GT5, LIFT_TOOLS)
    if not os.path.exists(known):
        say("lift: no %s here: skipped" % LIFT_TOOLS)
        return []
    now = lift_tools(rt)
    was = dict(l.split() for l in open(known, encoding="ascii") if l.strip() and not l.startswith("#"))
    say("lift: %d files make the translated code" % len(now))
    return ["%s %s: every player's PC would translate the whole game again at the update. Meant? python GT5/scripts/"
            "linux_check.py --write-lift. A test script belongs into tests/, not tools/." %
            (n, "is new" if n not in was else "is gone" if n not in now else "has changed")
            for n in sorted(set(now) | set(was)) if now.get(n) != was.get(n)]


# ---- main -----------------------------------------------------------------------------------------------------------


# ---- 6. the in-game menu's rows ---------------------------------------------------------------------------------------

def check_menu(rt, say):
    """The rows the in-game menu hides on Linux (rsx_vulkan_backend.c, k_vk_menu_hidden) against what the Linux build does
    with each setting (linux_settings_gen's verdicts): a row that does nothing must be hidden, a working one must not."""
    sys.path.insert(0, HERE)
    import settings_inventory as inv
    import renderer_parity as rp
    import linux_settings_gen as gen
    backend = read(os.path.join(rt, "libs", "video", "rsx_vulkan_backend.c"))
    m = re.search(r"k_vk_menu_hidden\[\] = \{(.*?)\n\};", backend, re.S)
    if not m:
        return []                      # a runtime without the menu on Linux, or a test's made-up one
    found = []
    body = blank_comments(m.group(1))
    both, _, linux = body.partition("#ifndef _WIN32")
    names = lambda t: set(re.findall(r'"([A-Z][A-Z0-9_]+)"', t))
    hidden, extra = names(body), names(linux)
    keys, _, _ = inv.collect(rt, os.path.join(GT5, "play.bat"))
    lists, wraps = rp.build_lists(rt), rp.wrap_files()
    if not os.path.exists(os.path.join(GT5, "config", "settings.toml")):
        return []
    import settings_gen
    for key in {s["key"] for s in settings_gen.rows(settings_gen.load(), True) if gen.here(s["when"]) is not None}:
        if key not in keys:
            continue
        lin = gen.verdict(key, rp.verdicts(key, keys[key], lists, rt, wraps))[0]
        if lin == "no" and key not in hidden:
            found.append("the in-game menu shows %s on Linux, where it does nothing: add it to k_vk_menu_hidden "
                         "(rsx_vulkan_backend.c), under #ifndef _WIN32" % key)
        elif lin != "no" and key in extra:
            found.append("the in-game menu hides %s on Linux, where it works: take it out of k_vk_menu_hidden" % key)
    say("menu: %d settings hidden on Linux" % len(hidden))
    return found


def run(rt, only=CHECKS, verbose=False, out=print, dev=None):
    """The findings, as lines. dev: another dev tree than this script's (the tests' made-up trees)."""
    global DEV, GT5
    if dev:
        DEV, GT5 = os.path.abspath(dev), os.path.join(os.path.abspath(dev), "GT5")
    _ROOTS.clear()
    _ROOTS.update({"": DEV, "runtime": rt})
    _REG.clear()
    _SCOPES.clear()

    def say(s):
        if verbose:
            out("  " + s)

    files = {}
    files.update(runtime_sources(rt))
    files.update(gt5_sources())
    lin_files = [p for p, (w, l) in files.items() if l]
    found = []
    for c in only:
        if c == "table":
            got = check_table(rt, lin_files, say)
        elif c == "winonly":
            got = check_winonly(files, say, verbose)
        elif c == "lists":
            got = check_lists(say)
        elif c == "headers":
            got = check_headers(files, rt, say)
        elif c == "settings":
            got = check_settings(rt, say)
        elif c == "menu":
            got = check_menu(rt, say)
        elif c == "lift":
            got = check_lift(rt, say)
        else:
            raise SystemExit("linux_check: no check named %s (%s)" % (c, ", ".join(CHECKS)))
        found += ["[%s] %s" % (c, g) for g in got]
    return found


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--runtime")
    ap.add_argument("--only", help="comma-separated: " + ",".join(CHECKS))
    ap.add_argument("--verbose", "-v", action="store_true")
    ap.add_argument("--write-lift", action="store_true", help="what the translated code is made with has changed on purpose")
    a = ap.parse_args(argv)
    rt = find_runtime(a.runtime)
    if not rt:
        print("linux_check: no runtime checkout found (give --runtime: the runtime fork, a worktree of it, or the "
              "ps3recomp folder setup.sh made)")
        return 2
    if a.write_lift:
        with open(os.path.join(GT5, LIFT_TOOLS), "w", encoding="ascii", newline="\n") as f:
            f.write("# what the game's translated code is made with, as last shipped (linux_check.py --write-lift)\n")
            f.writelines("%s %s\n" % kv for kv in sorted(lift_tools(rt).items()))
        print("wrote GT5/scripts/lift_tools.txt")
    only = tuple(x.strip() for x in a.only.split(",")) if a.only else CHECKS
    print("linux_check: dev %s, runtime %s" % (DEV, rt))
    found = run(rt, only, a.verbose)
    for f in found:
        print(f)
    if found:
        print("linux_check: FAILED (%d found; each would stop or weaken the Linux build)" % len(found))
        return 1
    print("linux_check: OK (%s)" % ", ".join(only))
    return 0


if __name__ == "__main__":
    sys.exit(main())
