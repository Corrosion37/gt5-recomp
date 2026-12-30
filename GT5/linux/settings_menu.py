#!/usr/bin/env python3
"""The settings of GT5 Recomp on Linux and the Steam Deck, in a terminal: the launcher's and the F1 menu's rows.

    bash GT5/play.sh settings              (or: python3 GT5/linux/settings_menu.py)
    python3 GT5/linux/settings_menu.py --list                 every row, its value and its name in settings.sh
    python3 GT5/linux/settings_menu.py --get GT5_SPEED
    python3 GT5/linux/settings_menu.py --set GT5_SPEED=60     (--set NAME= : as it comes)
    python3 GT5/linux/settings_menu.py --deck on|off          the Steam Deck settings (GT5_PRESET=deck)
    python3 GT5/linux/settings_menu.py --first [new]          setup.sh: the resolution this graphics card starts with
    python3 GT5/linux/settings_menu.py --plain                numbered menus instead of the full-screen one

It writes GT5/settings.sh, the file play.sh reads after its own lines ("export NAME=value", one a line), at each change;
lines of your own in that file stay where they are. The rows come from settings_pages.json beside this file, which
linux_settings_gen.py makes from the one list of the settings. Nothing written is what the game does by itself, and a row
shows what that comes to on this PC.

Keys: arrows, Enter, Esc (or Backspace), Del (as it comes), Q. A controller works too where Linux lets this program read
it (/dev/input/js*): D-pad or left stick, A, B, Start. Needs only Python 3 (curses for the full-screen menu; without it,
or with --plain, numbered menus).
"""
import glob
import json
import os
import re
import socket
import struct
import subprocess
import sys
import unicodedata

HERE = os.path.dirname(os.path.abspath(__file__))
TABLE = os.path.join(HERE, "settings_pages.json")
DECK_PRODUCTS = ("Jupiter", "Galileo")      # the Steam Deck LCD and OLED (DMI product name), as setup.sh checks

# The game's languages in their own words (the launcher's and the F1 menu's list, Rows.cs and gt5_menu_rows.cpp).
TONGUES = [("en", "English (US)"), ("en-gb", "English (UK)"), ("fr", "Français"), ("es", "Español"), ("de", "Deutsch"),
           ("it", "Italiano"), ("nl", "Nederlands"), ("pt", "Português"), ("pt-br", "Português (Brasil)"), ("ru", "Русский"),
           ("pl", "Polski"), ("tr", "Türkçe"), ("fi", "Suomi"), ("sv", "Svenska"), ("da", "Dansk"), ("no", "Norsk"),
           ("ja", "日本語"), ("ko", "한국어"), ("zh-t", "中文（繁體）"), ("zh-s", "中文（简体）")]


# ---- texts ------------------------------------------------------------------------------------------------------

def system_language(env=None):
    """The system's language as a value of PS3_LANG: what the game takes with none chosen (cellSysutil.c,
    sysutil_locale_code)."""
    env = os.environ if env is None else env
    for k in ("LC_ALL", "LC_MESSAGES", "LANG"):
        m = re.match(r"([A-Za-z]{2,3})(?:[_-]([A-Za-z]+))?", env.get(k) or "")
        ll, cc = (m.group(1).lower(), (m.group(2) or "").lower()) if m else ("", "")
        if not m or env[k].startswith(("C.", "POSIX")) or env[k] == "C":
            continue
        if ll == "zh":
            return "zh-t" if cc in ("tw", "hk", "mo", "hant") else "zh-s"
        if ll in ("nb", "nn"):
            return "no"
        if ll == "pt" and cc == "br":
            return "pt-br"
        if ll == "en" and cc in ("gb", "au", "nz", "ie", "za", "in"):
            return "en-gb"
        return ll if ll in [c for c, _ in TONGUES] else "en"
    return "en"


class Texts:
    """The table's words in one language: a name there is a list, one word for each language, English where it has none."""

    def __init__(self, table, lang):
        lang = (lang or "").lower()
        lang = "zh" if lang.startswith("zh") else "pt-br" if lang.startswith("pt") else lang.split("-")[0]
        self.words = table["words"]
        self.at = table["langs"].index(lang) if lang in table["langs"] else 0

    def of(self, name):
        return (name[self.at] if self.at < len(name) else "") or name[0]

    def word(self, english):
        return self.of(self.words[english])


# ---- GT5/settings.sh --------------------------------------------------------------------------------------------

ASSIGN = re.compile(r"^\s*(?:export\s+)?([A-Za-z_][A-Za-z0-9_]*)=(.*)$")
UNSET = re.compile(r"^\s*unset\s+([A-Za-z_][A-Za-z0-9_]*)\s*(?:#.*)?$")
SAFE = re.compile(r"^[A-Za-z0-9_.,:/+@%=-]+$")
NAME = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
HEADER = "# Your own settings for play.sh, one \"export NAME=value\" a line; they win over play.sh's."


def shell_word(s):
    """The value of one shell word (quotes, backslashes; a # after blanks starts a comment). None when the text is
    more than one word or something this file can't read back (a $ to expand, a command)."""
    out, i, n = [], 0, len(s)
    while i < n:
        c = s[i]
        if c in " \t":
            rest = s[i:].strip()
            return "".join(out) if (not rest or rest.startswith("#")) else None
        if c == "'":
            j = s.find("'", i + 1)
            if j < 0:
                return None
            out.append(s[i + 1:j])
            i = j + 1
        elif c == '"':
            i += 1
            while i < n and s[i] != '"':
                if s[i] == "\\" and i + 1 < n and s[i + 1] in '"\\$`':
                    out.append(s[i + 1])
                    i += 2
                    continue
                if s[i] in "$`":
                    return None
                out.append(s[i])
                i += 1
            if i >= n:
                return None
            i += 1
        elif c == "\\" and i + 1 < n:
            out.append(s[i + 1])
            i += 2
        elif c in "$`;&|<>()":
            return None
        else:
            out.append(c)
            i += 1
    return "".join(out)


def shell_quote(v):
    # A path typed as ~/Music: the ~ and its / stay outside the quotes, so that bash turns them into the home folder
    # (the game itself doesn't; inside quotes it would get a folder named "~").
    if v == "~" or v == "~/":
        return v
    if v.startswith("~/"):
        return "~/" + shell_quote(v[2:])
    return v if SAFE.match(v) else "'" + v.replace("'", "'\\''") + "'"


def shell_depth(line):
    """How many blocks (if, for, while, until, case, { ... }) a line opens, less those it closes."""
    d, start = 0, True
    for w in re.findall(r"#.*|'[^']*'|\"[^\"]*\"|[;&|]+|[^\s;&|]+", line):
        if w[0] == "#":
            break
        if w[0] in ";&|":
            start = True
            continue
        if start:
            d += (w in ("if", "for", "while", "until", "case", "select", "{")) - (w in ("fi", "done", "esac", "}"))
        elif w == "{" and line.split("{")[0].rstrip().endswith("()"):
            d += 1                                       # name() {
        start = start and w in ("then", "do", "else", "elif", "!", "{")
    return d


class SettingsFile:
    """GT5/settings.sh: read, changed one setting at a time, written back with the other lines as they were."""

    def __init__(self, path):
        self.path = path
        self.reload()

    def reload(self):
        """The file as it is now. Bytes that are not UTF-8 (a line from a Windows settings.bat, an editor's Latin-1)
        are kept as they are and written back unchanged."""
        try:
            with open(self.path, "rb") as f:
                data = f.read()
        except OSError:
            self.lines = []
            return
        if data.startswith(b"\xef\xbb\xbf"):
            data = data[3:]
        self.lines = data.decode("utf-8", "surrogateescape").replace("\r\n", "\n").split("\n")
        if self.lines and self.lines[-1] == "":
            self.lines.pop()

    def _parse(self, line):
        """("set", key, value) / ("unset", key, None) / None (a line of the player's own)."""
        m = UNSET.match(line)
        if m:
            return "unset", m.group(1), None
        m = ASSIGN.match(line)
        if m:
            v = shell_word(m.group(2))
            if v is not None:
                return "set", m.group(1), v
        return None

    def get(self, key):
        """(state, value): ("set", v), ("unset", "") or (None, "") when the file doesn't name it. The last line wins,
        as when the shell reads the file."""
        state, value = None, ""
        for line in self.lines:
            p = self._parse(line)
            if p and p[1] == key:
                state, value = p[0], p[2] or ""
        return state, value

    def put(self, key, line):
        """Every line of the key becomes this one, in its place; without one it goes to the end. None: they are removed.
        Never only some of them: with one in each half of a player's own if ... else ... fi, a half left empty is an
        error at which the shell stops reading the file."""
        found, keep, depth = False, [], 0
        for l in self.lines:
            p = self._parse(l)
            if p and p[1] == key:
                found = True
                indent = l[:len(l) - len(l.lstrip())]
                if line is not None:
                    keep.append(indent + line)
                elif depth > 0:
                    keep.append(indent + ":")          # the shell's "nothing": the block stays whole
                continue
            depth += shell_depth(l)
            keep.append(l)
        if line is not None and not found:
            if not keep:
                keep.append(HEADER)
            keep.append(line)
        self.lines = keep

    def save(self):
        """Written whole to a new file, then put in its place: a crash or a power cut leaves the old file or the new
        one, never half of one. A link (settings.sh kept elsewhere) stays a link; the file's permissions stay."""
        path = os.path.realpath(self.path)
        tmp = path + ".new"
        try:
            mode = os.stat(path).st_mode & 0o7777
        except OSError:
            mode = None
        data = ("\n".join(self.lines) + ("\n" if self.lines else "")).encode("utf-8", "surrogateescape")
        with open(tmp, "wb") as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        if mode is not None:
            try:
                os.chmod(tmp, mode)
            except OSError:
                pass
        os.replace(tmp, path)


# ---- this PC ----------------------------------------------------------------------------------------------------

def read_text(path):
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            return f.read()
    except OSError:
        return ""


def is_steam_deck(root="/sys/devices/virtual/dmi/id"):
    return read_text(os.path.join(root, "product_name")).strip() in DECK_PRODUCTS


# play.sh's note at the top of logs/play.err when it was started as "bash GT5/play.sh deck" (its notes= line).
PLAY_DECK_NOTE = "[play.sh] Steam Deck settings: on (play.sh deck)."


def started_with_deck(gt5_dir):
    """The last start was bash GT5/play.sh deck, which turns the Steam Deck settings on whatever settings.sh says
    (and each start made the same way does again): play.sh's note at the top of logs/play.err says so."""
    return PLAY_DECK_NOTE in (line.strip() for line in read_text(os.path.join(gt5_dir, "logs", "play.err"))[:4096].splitlines())


def build_options(gt5_dir):
    """What setup.sh built in (GT5/build-linux/CMakeCache.txt), as play.sh reads it."""
    cache = read_text(os.path.join(gt5_dir, "build-linux", "CMakeCache.txt"))
    return {"detail": bool(re.search(r"^GT5_LINUX_DETAIL:[A-Z]*=ON", cache, re.M)),
            "native": bool(re.search(r"^GT5_PPU_NATIVE:[A-Z]*=ON", cache, re.M))}


def lan_addresses():
    addrs = [a for a in run_text("hostname", "-I").split() if re.match(r"^\d+\.\d+\.\d+\.\d+$", a) and not a.startswith(("127.", "169.254."))]
    if not addrs:
        try:      # the address the PC would send from; a UDP "connect" sends nothing
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.connect(("192.0.2.1", 9))
            a = s.getsockname()[0]
            s.close()
            if not a.startswith("127."):
                addrs = [a]
        except OSError:
            pass
    return addrs


def controllers(text=None):
    """(the wheel's name, a pad's name, a PlayStation controller is there) from /proc/bus/input/devices; "" for none. What
    is a wheel goes by the game's own rule (wheel_host_win.c, score): its name, or force feedback that isn't a pad's."""
    text = read_text("/proc/bus/input/devices") if text is None else text
    wheel = pad = ""
    sony = False
    for part in text.split("\n\n"):
        m = re.search(r'^N: Name="(.*)"', part, re.M)
        if not m or not re.search(r"^H: Handlers=.*\bjs\d", part, re.M):
            continue
        name = m.group(1).strip()
        ff = re.search(r"^B: FF=([0-9a-f ]+)", part, re.M)
        bits = [int(x, 16) for x in reversed(ff.group(1).split())] if ff else []
        force = any(n // 64 < len(bits) and bits[n // 64] >> (n % 64) & 1 for n in (0x52, 0x53))     # FF_CONSTANT, FF_SPRING
        is_wheel = re.search(r"wheel|driving|racing|\bbase\b", name, re.I)
        is_pad = re.search(r"pad|joystick|controller|vibration|rumble|stick", name, re.I)
        if re.search(r"wheel|driving force", name, re.I) or force and (is_wheel or not is_pad):
            wheel = wheel or name
        else:
            pad = pad or name
            sony = sony or bool(re.search(r"\bVendor=054c\b", part, re.I))
    return wheel, pad, sony


def files(folder, end):
    try:
        return sorted((n for n in os.listdir(folder) if n.lower().endswith(end) and not n.startswith(".")), key=str.lower)
    except OSError:
        return []


class Pc:
    """What the rows ask about this PC; each looked up once, when a row first needs it. The tests fill it in."""
    LOOK = {"screen": lambda: this_screen(), "hz": lambda: this_rate(), "card": lambda: this_card(), "addresses": lan_addresses,
            "devices": controllers, "language": system_language, "deck": is_steam_deck}

    def __init__(self, **known):
        self.__dict__.update(known)

    def __getattr__(self, name):
        if name not in Pc.LOOK:
            raise AttributeError(name)
        self.__dict__[name] = Pc.LOOK[name]()
        return self.__dict__[name]


# ---- the rows and their values ----------------------------------------------------------------------------------

def one_of(v, listed):
    """v is one of "a|b|c"."""
    return v.strip().lower() in [x.strip().lower() for x in listed.split("|")]


def unset(v):
    return v.strip().lower() in ("", "auto")


class Pick:
    """A value of a row: its name, the switches it writes, and the sets of switches that mean it."""

    def __init__(self, name, sets, means=None):
        self.name, self.sets = name, sets
        self.means = means if means is not None else [[list(x) for x in sets]]


# What the game measures and decides for itself (GT5/src/gt5_auto.cpp), in the order of scratch/measured_pc.txt.
OWN = ("LD_RES_TARGET", "LD_SHADOWS", "LD_REFLECTIONS", "PS3_DETAIL_DIST", "LD_ANISO")


class Model:
    def __init__(self, gt5_dir, table=None, options=None, pc=None, deck_arg=None):
        self.gt5_dir = gt5_dir
        # the last start was play.sh deck (started_with_deck): the rows show what it used
        self.deck_arg = started_with_deck(gt5_dir) if deck_arg is None else deck_arg
        if table is None:
            with open(TABLE, encoding="utf-8") as f:
                table = json.load(f)
        self.table = table
        self.file = SettingsFile(os.path.join(gt5_dir, "settings.sh"))
        self.options = build_options(gt5_dir) if options is None else options
        self.pc = pc or Pc()
        self.rows = {r["id"]: r for p in table["pages"] for r in p["rows"]}
        self.texts = Texts(table, self.language())

    def language(self):
        return self.value("PS3_LANG")[0] or self.pc.language

    # what is set
    def deck_file(self):
        return self.file.get("GT5_PRESET")[1] == "deck"

    def deck_on(self):
        """The Steam Deck block counts: GT5_PRESET=deck in settings.sh, or the last start was play.sh deck ("off" there
        wins over that)."""
        return self.deck_file() or self.deck_arg and self.file.get("GT5_PRESET")[1] != "off"

    def base(self, key):
        """(value, source) without a line of the file: the Steam Deck block's, play.sh's, or nothing (the game's own)."""
        if key != "GT5_PRESET" and self.deck_on() and key in self.table["deck"]:
            return self.table["deck"][key], "deck"
        if key in self.table["play_sh"]:
            return self.table["play_sh"][key], "play.sh"
        return "", "game"

    def value(self, key):
        """(value, source): source is "file", "deck", "play.sh" or "game"."""
        state, v = self.file.get(key)
        if state == "set":
            return v, "file"
        if state == "unset" and self.base(key)[1] != "deck":
            return "", "file"
        return self.base(key)

    def now(self, key):
        """The value as the rows know it: what older versions wrote is what it is called now."""
        if key == "GT5_PRESET":
            return "deck" if self.deck_on() else ""
        v = self.value(key)[0].strip()
        return next((b for k, a, b in self.table["old"] if k == key and a == v), v)

    def put(self, key, value):
        """One line of the file: the value there is without one takes the line out; nothing over play.sh's = unset."""
        value = value.strip()
        b, src = self.base(key)
        if value == b and (src != "deck" or self.deck_file()):
            # (the Deck's value while only play.sh deck turns the block on is written: a plain start has it too)
            line = None
        elif value == "":
            # over play.sh's own line: unset it after; over the Steam Deck block, which fills only names that are not
            # set at all: set to nothing (the game reads an empty value as not set)
            line = "unset " + key if src == "play.sh" else ("export %s=" % key) if src == "deck" else None
        else:
            line = "export %s=%s" % (key, shell_quote(value))
        self.file.put(key, line)

    def write(self, sets):
        """The file is read again first, so that a line changed meanwhile (an editor, setup.sh --deck) stays."""
        self.file.reload()
        for k, v in sets:
            self.put(k, v)
        self.file.save()

    # which rows there are
    def holds(self, word):
        k, eq, v = word.partition("=")
        if not eq:
            return {"deck": lambda: self.pc.deck or self.deck_on(), "wheel": lambda: self.pc.devices[0] != "",
                    "sony": lambda: self.pc.devices[2], "wide": lambda: max(self.size()) * 9 > min(self.size()) * 16 + min(self.size()) / 4}[k]()
        return one_of(self.language() if k == "lang" else self.now(k), v)

    def there(self, when):
        return all(any(self.holds(x) for x in w.lstrip("!").split("+")) != w.startswith("!") for w in when.split())

    def shown_rows(self, page):
        return [r for r in page["rows"] if self.options.get(r.get("needs"), True) and self.there(r["when"]) and
                (r["kind"] != "choice" or len(self.picks(r)) > 1)]

    # a choice's values
    def size(self):
        w, h = self.pc.screen
        return (w, h) if w > 0 and h > 0 else (1920, 1080)

    def picks(self, row):
        make = {"resolutions": self.resolutions, "rates": self.rates, "languages": self.languages, "controllers": self.controllers,
                "addresses": lambda key: [Pick(a, [(key, a)]) for a in self.pc.addresses]}.get(row.get("source"))
        if make:
            return make(row["key"])
        name = self.texts.of
        every = [(Pick(name(v["name"]), v["sets"], v["is"]), not v.get("hidden") and self.there(v.get("when", ""))) for v in row["values"]]
        offered = any(self.in_force(p) for p, on in every if on)
        out = [p for p, on in every if on or not offered and self.in_force(p) and any(self.now(k) for k, _ in p.means[0])]
        if row.get("source") == "quality":
            out[self.own_step()].sets = [(k, "") for k, _ in out[self.own_step()].sets]     # by itself: nothing set
        if row.get("source") == "looks":
            files_ = ("GT5_LOOK_FILE", "GT5_LOOK_LUT")
            for p in out:
                p.sets = list(p.sets) + [(k, "") for k in files_]
                p.means = [list(m) + [(k, "") for k in files_] for m in p.means]
            for n in files(os.path.join(self.gt5_dir, "looks"), ".txt"):
                out.append(Pick(n[:-4], [("GT5_LOOK_FILE", n[:-4]), ("GT5_LOOK_LUT", "")], [[("GT5_LOOK_FILE", n[:-4])]]))
            for n in files(os.path.join(self.gt5_dir, "looks"), ".cube"):
                out.append(Pick(n[:-5], [("GT5_LOOK_LUT", n), ("GT5_LOOK_FILE", "")], [[("GT5_LOOK_LUT", n)]]))
        if row.get("source") == "hud":
            own = [x for v in row["values"] for m in v["is"] for _, x in m]
            out += [Pick(n[:-4], [(row["key"], n[:-4])]) for n in files(os.path.join(self.gt5_dir, "hud"), ".txt")
                    if re.match(r"^[A-Za-z0-9 _-][A-Za-z0-9 _.-]{0,39}$", n[:-4]) and not any(one_of(n[:-4], x) for x in own)]
        return out

    def resolutions(self, key):
        w, h = max(self.size()), min(self.size())
        own = self.by_itself(key)
        own = h if own * 100 >= h * 99 else own
        cur = self.now(key)
        steps = {2880, 2160, 1440, 1080, 900, 720, 540, h, own} | ({int(cur)} if cur.isdigit() and 240 <= int(cur) <= 4320 else set())
        return [Pick("%d x %d" % (int(n * w / h / 2 + 0.5) * 2, n), [(key, "" if n == own else str(n))],
                     [[(key, ("|auto|" if n == own else "") + str(n))]]) for n in sorted(steps)]          # right is more, here and in every row of sizes

    def rates(self, key):
        hz, cur = self.pc.hz, self.now(key)
        name = self.texts.word("{0} (screen)")
        if not hz:                                        # not known: the word alone
            name = re.sub(r"[{0}()（）\s]", "", name)
            name = name[:1].upper() + name[1:]
        above = cur.isdigit() and 0 < hz and int(cur) >= hz - 1
        own = Pick(name.replace("{0}", str(hz)), [(key, "")], [[(key, "|display|0|auto" + ("|" + cur if above else ""))]])
        steps = {30, 60, 90, 120, 144, 165, 240} | ({int(cur)} if cur.isdigit() and int(cur) > 0 and not above else set())
        return [Pick(str(n), [(key, str(n))]) for n in sorted(steps) if not hz or n < hz - 1] + [own, Pick(self.texts.word("No limit"), [(key, "max")])]

    def languages(self, key):
        own = dict(TONGUES)[self.pc.language]
        # Nothing written goes on following the system. Older versions had a language of its own for this program.
        one = lambda name, code, means: Pick(name, [(key, code), ("GT5_LAUNCHER_LANG", ""), ("GT5_MENU_LANG", "")], [[(key, means)]])
        return [one(own, "", "|" + self.pc.language)] + [one(n, c, c) for c, n in TONGUES if n != own]

    def controllers(self, key):
        wheel, pad, _ = self.pc.devices
        if not wheel:
            return []
        was = self.now(key)                                # one picked by its number stays picked
        named = was if was and not one_of(was, "on|1|off|0|no|virtual") else ""
        return [Pick(wheel, [(key, named)], [[(key, "|on|1" + ("|" + named if named else ""))]]),
                Pick(pad or self.texts.word("Keyboard"), [(key, "off")], [[(key, "off|0|no|virtual")]])]

    # what stands for a switch that isn't set
    def own_step(self):
        """Quality's step of this graphics card when nothing is chosen, by its own memory (gt5_auto.cpp has the rule)."""
        name, mb = self.pc.card
        if mb <= 0:
            return {-1: 2, 0: 1, 1: 2, 2: 2}.get(gpu_tier(name), 3)
        return 1 if mb < 3 * 1024 else 2 if mb < 9728 else 3

    def of_quality(self, key):
        """What the card's own step gives a switch; None: Quality has nothing to do with it."""
        for k, v in self.rows["quality"]["values"][self.own_step()]["sets"]:
            if k == key:
                return v
        return None

    def measured(self):
        """The numbers of the last races, in OWN's order; None: no race yet."""
        t = read_text(os.path.join(self.gt5_dir, "scratch", "measured_pc.txt"))
        m, v = re.search(r"\nplan (\d+) (\d+) (\d+) (\d+) ", t), re.search(r"\nview (\d+) ", t)
        if not t.startswith("gt5 measured on this PC, ") or not m:
            return None
        n = [int(x) for x in m.groups()]
        return [min(n[0], 4320), min(n[1], 2), min(n[2], 3), min(n[3], 3), min(int(v.group(1)), 2) if v else 2]

    def by_itself(self, key):
        """What a switch that isn't set comes to: what the races showed, before the first one what the card starts with (for
        the resolution a number), for the others Quality's."""
        if key not in OWN:
            return self.of_quality(key)
        p, step = self.measured(), self.own_step()
        i = OWN.index(key)
        if i == 0:
            first = self.now("LD_RES_FIRST")
            return p[0] if p else int(first) if first.isdigit() and int(first) >= 240 else 9999
        n = p[i] if p else (0, (0, 1, 1, 2)[step], int(step >= 2), 0, 2)[i]
        return (("standard", "high", "ultra"), ("1", "2", "4", "8"), ("100", "130", "160", "200"), ("4", "8", "16"))[i - 1][n]

    # the one in force
    def in_force(self, pick):
        return any(m and all(one_of(self.now(k), v) for k, v in m) for m in pick.means)

    def at(self, row, picks):
        """The place of the value in force; -1: none of them."""
        if row.get("source") == "quality":
            keys = [k for k, _ in picks[0].means[0]]
            if all(unset(self.now(k)) for k in keys):
                return min(self.own_step(), len(picks) - 1)
            for i, p in enumerate(picks):                  # a switch that isn't set is what the card's own step makes of it
                if all(one_of((self.of_quality(k) or "") if unset(self.now(k)) else self.now(k), v) for k, v in p.means[0]):
                    return i
            return -1
        q = self.by_itself(row["key"]) if row.get("key") and unset(self.now(row["key"])) else None
        own = next((i for i, p in enumerate(picks) if q is not None and one_of(str(q), p.means[0][0][1])), -1)
        if own >= 0 and row["key"] in OWN:                 # nobody chose it: what the game decided
            return own
        return next((i for i, p in enumerate(picks) if self.in_force(p)), own)

    def by_shadows(self):
        """The scenery's shadows come with Ultra shadows when nobody chose (gt5_envshadow.cpp)."""
        v = self.now("LD_SHADOWS")
        return one_of(self.by_itself("LD_SHADOWS") if unset(v) else v, "ultra|4")

    def is_on(self, row):
        v = self.now(row["key"])
        if row["key"] == "PS3_TRACK_SHADOWS" and unset(v):
            return self.by_shadows()
        return True if one_of(v, row["on"]) else False if one_of(v, row["off"]) else not one_of(v, "|0|off|no|false")

    def number(self, row):
        try:
            return float(self.now(row["key"]).replace(",", ".") or row["shown"])
        except ValueError:
            return float(row["shown"])

    def shown(self, row):
        """The value as the row says it."""
        t = self.texts
        if row["kind"] == "toggle":
            return t.word("On" if self.is_on(row) else "Off")
        if row["kind"] == "number":
            return "%g%s" % (self.number(row), row.get("unit", ""))
        if row["kind"] == "text":
            return self.now(row["key"]) or row.get("shown", "")
        picks = self.picks(row)
        i = self.at(row, picks)
        if i >= 0:
            return picks[i].name
        v = self.now(row["key"]) if row.get("key") else ""
        return v + row.get("unit", "") if v else t.word("Custom")

    # a change
    def choose(self, row, pick):
        sets = [list(s) for s in pick.sets]
        if len(sets) == 1 and row.get("source") != "resolutions" and sets[0][1] == self.by_itself(row.get("key", "")):
            sets[0][1] = ""                                # what the game has there by itself isn't written
        self.write(sets)
        if row["id"] == "language":
            self.texts = Texts(self.table, self.language())

    def turn(self, row, on):
        v = (row["on"] if on else row["off"]).split("|")[0]
        if row["key"] == "PS3_TRACK_SHADOWS" and on == self.by_shadows():
            v = ""                                          # what it is by itself isn't written: it goes on by the shadows
        self.write([(row["key"], "off" if row["id"] == "deck" and not on and self.deck_arg else v)])

    def write_number(self, row, x):
        x = min(float(row["max"]), max(float(row["min"]), x))
        self.write([(row["key"], "" if abs(x - row["shown"]) < row["step"] / 100 else "%g" % x)])

    def step(self, row, d):
        """Left or right on a row. False: nothing to change."""
        if row["kind"] == "toggle":
            self.turn(row, not self.is_on(row))
        elif row["kind"] == "number":
            self.write_number(row, self.number(row) + d * row["step"])
        elif row["kind"] == "choice":
            picks = self.picks(row)
            i = self.at(row, picks)
            if i >= 0 and (row.get("unit") or row.get("source") in ("resolutions", "rates")) and not 0 <= i + d < len(picks):
                return False                                # past the largest comes no small one
            self.choose(row, picks[(i + d) % len(picks) if i >= 0 else 0 if d > 0 else -1])
        else:
            return False
        return True

    def undo(self, row):
        """As it comes: no line of the player's for any switch the row writes."""
        keys = [row["key"]] if row.get("key") else []
        if row["kind"] == "choice":
            keys += [k for p in self.picks(row) for k, _ in p.sets if k not in keys]
        self.file.reload()
        for k in keys:
            self.file.put(k, None)
        self.file.save()
        self.texts = Texts(self.table, self.language())


# ---- a controller, read from /dev/input/js* -----------------------------------------------------------------------

class Pad:
    """Joystick events (linux/joystick.h: struct js_event {u32 time; s16 value; u8 type; u8 number}) as menu keys.
    Buttons go by what the driver says each one is (JSIOCGBTNMAP: A / cross = BTN_SOUTH enter, B / circle =
    BTN_EAST back, Start / Options = BTN_START quit, BTN_DPAD_*, xpad's D-pad buttons BTN_TRIGGER_HAPPY1-4), so the
    PlayStation drivers' order (cross, circle, triangle, square, L1, R1, L2, R2, share, options) works as Steam
    Input's and xpad's (A, B, X, Y, LB, RB, back, start) does. Without that answer, or on a pad with no BTN_SOUTH:
    xpad's numbers (A=0 B=1 Start=7, D-pad buttons 11-14). The D-pad as axes 6/7, the left stick on axes 0/1.
    Nothing happens when no device can be read."""
    EV = struct.Struct("IhBB")
    FIXED = {0: "enter", 1: "back", 7: "quit", 11: "left", 12: "right", 13: "up", 14: "down"}
    BY_CODE = {0x130: "enter", 0x131: "back", 0x13b: "quit", 0x220: "up", 0x221: "down", 0x222: "left",
               0x223: "right", 0x2c0: "left", 0x2c1: "right", 0x2c2: "up", 0x2c3: "down"}
    JSIOCGBTNMAP = 0x84006A34          # _IOR('j', 0x34, __u16[KEY_MAX - BTN_MISC + 1]), KEY_MAX 0x2ff

    def __init__(self, paths=None):
        self.fds, self.axis, self.maps = [], {}, {}
        for p in sorted(glob.glob("/dev/input/js*")) if paths is None else paths:
            try:
                fd = os.open(p, os.O_RDONLY | os.O_NONBLOCK)
            except OSError:
                continue
            self.fds.append(fd)
            self.maps[fd] = self.buttons(self.button_codes(fd))

    @staticmethod
    def button_codes(fd):
        """The key code of each button number, or None when the driver doesn't say."""
        try:
            import array
            import fcntl
            buf = array.array("H", [0] * 512)
            fcntl.ioctl(fd, Pad.JSIOCGBTNMAP, buf, True)
            return list(buf)
        except (ImportError, OSError, ValueError, OverflowError):
            return None

    @classmethod
    def buttons(cls, codes):
        """Button number -> menu key, from the codes (FIXED when there are none, or no A / cross among them)."""
        if not codes or 0x130 not in codes:
            return cls.FIXED
        return {i: cls.BY_CODE[c] for i, c in enumerate(codes) if c in cls.BY_CODE}

    def event(self, data, bmap=None):
        _, value, typ, num = self.EV.unpack(data)
        if typ & 0x80:          # the device's starting state
            return None
        if typ & 0x01 and value == 1:
            return (self.FIXED if bmap is None else bmap).get(num)
        if typ & 0x02:
            old = self.axis.get(num, 0)
            now = -1 if value < -16000 else 1 if value > 16000 else 0
            self.axis[num] = now
            if now and now != old:
                if num in (0, 6):
                    return "left" if now < 0 else "right"
                if num in (1, 7):
                    return "up" if now < 0 else "down"
        return None

    def poll(self):
        out = []
        for fd in self.fds:
            while True:
                try:
                    data = os.read(fd, self.EV.size)
                except (BlockingIOError, OSError):
                    break
                if len(data) < self.EV.size:
                    break
                a = self.event(data, self.maps.get(fd))
                if a:
                    out.append(a)
        return out

    def close(self):
        for fd in self.fds:
            try:
                os.close(fd)
            except OSError:
                pass


# ---- the menus --------------------------------------------------------------------------------------------------

def width(s):
    return sum(2 if unicodedata.east_asian_width(c) in "WF" else 0 if unicodedata.combining(c) else 1 for c in s)


def clip(s, w):
    out, n = [], 0
    for c in s:
        cw = 2 if unicodedata.east_asian_width(c) in "WF" else 1
        if n + cw > w:
            break
        out.append(c)
        n += cw
    return "".join(out)


class Page:
    """One page's rows as they are now (a change can bring or take others), and the one chosen."""

    def __init__(self, model, page):
        self.model, self.page, self.sel = model, page, 0
        self.again()

    def again(self):
        id = self.row()["id"] if getattr(self, "rows", None) else ""
        self.rows = self.model.shown_rows(self.page)
        self.sel = next((i for i, r in enumerate(self.rows) if r["id"] == id), max(0, min(self.sel, len(self.rows) - 1)))

    def row(self):
        return self.rows[self.sel] if self.rows else None

    def move(self, d):
        self.sel = max(0, min(len(self.rows) - 1, self.sel + d))

    def lines(self):
        """[(group, None) or (None, row's place)]: the rows with their groups' names between them."""
        out, group = [], None
        for i, r in enumerate(self.rows):
            if r.get("group") and r["group"] != group:
                group = r["group"]
                out.append((group, None))
            out.append((None, i))
        return out


def typed_number(row, typed):
    """A typed number; None: it isn't one."""
    try:
        x = float(typed.strip().rstrip("%").replace(",", "."))
    except ValueError:
        return None
    return None if x != x or x in (float("inf"), float("-inf")) else x


def typed_text(row, v):
    v = "".join(c for c in v if c != '"' and unicodedata.category(c) != "Cc")
    if row.get("plain"):
        v = "".join(c for c in v if c.isascii() and (c.isalnum() or c in " -_"))
    return v.strip()[: row.get("max", 240)]


ASCII = str.maketrans({"↑": "^", "↓": "v", "←": "<", "→": ">", "é": "e", "è": "e", "à": "a", "ä": "a", "ö": "o", "ü": "u", "ß": "ss"})


class CursesMenu:
    def __init__(self, model, curses_mod, pad=None):
        self.m, self.c, self.pad = model, curses_mod, pad
        self.pages = model.table["pages"]
        self.page_sel = 0

    def run(self, scr):
        c = self.c
        try:
            c.curs_set(0)
        except Exception:
            pass
        scr.keypad(True)
        self.wait_ms = 100 if self.pad and self.pad.fds else -1     # with a controller: look at it 10 times a second
        scr.timeout(self.wait_ms)
        page = None
        while True:
            if page is None:
                self.draw_pages(scr)
            else:
                self.draw_page(scr, page)
            a = self.key(scr)
            if a is None:
                continue
            if a == "quit" or a == "back" and page is None:
                return
            if page is None:
                if a in ("up", "down"):
                    self.page_sel = max(0, min(len(self.pages) - 1, self.page_sel + (1 if a == "down" else -1)))
                elif a in ("enter", "right"):
                    page = Page(self.m, self.pages[self.page_sel])
            elif a == "back":
                page = None
            elif a in ("up", "down", "pgup", "pgdn"):
                page.move({"up": -1, "down": 1, "pgup": -10, "pgdn": 10}[a])
            elif page.row():
                if a in ("left", "right"):
                    self.m.step(page.row(), -1 if a == "left" else 1)
                elif a == "undo":
                    self.m.undo(page.row())
                elif a == "enter":
                    self.change(scr, page.row())
                page.again()

    def key(self, scr):
        if self.pad and self.pad.fds:
            acts = self.pad.poll()
            if acts:
                return acts[0]
        ch = scr.getch()
        c = self.c
        if ch == -1:
            return None
        return {c.KEY_UP: "up", c.KEY_DOWN: "down", c.KEY_LEFT: "left", c.KEY_RIGHT: "right", c.KEY_ENTER: "enter",
                10: "enter", 13: "enter", 32: "enter", 27: "back", c.KEY_BACKSPACE: "back", 127: "back", 8: "back",
                ord("q"): "quit", ord("Q"): "quit", c.KEY_PPAGE: "pgup", c.KEY_NPAGE: "pgdn", c.KEY_DC: "undo",
                ord("k"): "up", ord("j"): "down", ord("h"): "left", ord("l"): "right"}.get(ch)

    def put(self, scr, y, x, s, attr=0):
        h, w = scr.getmaxyx()
        if 0 <= y < h and x < w - 1:
            s = clip(s, w - 1 - x)
            try:
                scr.addstr(y, x, s, attr)
            except UnicodeError:
                # a terminal whose language setting can't show these letters (LC_ALL=C ...): ? in their place
                try:
                    scr.addstr(y, x, s.translate(ASCII).encode("ascii", "replace").decode("ascii")[: w - 1 - x], attr)
                except (UnicodeError, self.c.error):
                    pass
            except self.c.error:
                pass

    def frame(self, scr, *title):
        scr.erase()
        h, w = scr.getmaxyx()
        self.put(scr, 0, 1, "  ".join((self.m.texts.word("Settings"),) + title), self.c.A_BOLD)
        self.put(scr, h - 1, 1, "↑↓  ←→  Enter  Del  Esc" if title else "↑↓  Enter  Esc", self.c.A_DIM)
        return h, w

    def draw_pages(self, scr):
        self.frame(scr)
        for i, p in enumerate(self.pages):
            self.put(scr, 2 + i, 1, " " + self.m.texts.of(p["name"]) + " ", self.c.A_REVERSE if i == self.page_sel else 0)
        scr.refresh()

    def draw_page(self, scr, page):
        t = self.m.texts
        h, w = self.frame(scr, t.of(page.page["name"]))
        lines = page.lines()
        n = max(1, h - 4)
        at = next((i for i, l in enumerate(lines) if l[1] == page.sel), 0)
        first = max(0, min(at - n // 2, len(lines) - n))
        lw = min(44, max(22, w // 2))
        for y, (group, i) in enumerate(lines[first:first + n], 2):
            if i is None:
                self.put(scr, y, 1, t.of(group), self.c.A_DIM)
                continue
            r = page.rows[i]
            name = clip(t.of(r["name"]), lw - 3)
            line = " " + name + " " * (lw - 1 - width(name)) + clip(self.m.shown(r), max(1, w - lw - 5)) + " "
            self.put(scr, y, 1, line, self.c.A_REVERSE if i == page.sel else 0)
        scr.refresh()

    def change(self, scr, row):
        if row["kind"] == "toggle":
            self.m.step(row, 1)
        elif row["kind"] == "choice":
            picks = self.m.picks(row)
            now = self.m.at(row, picks)
            sel = max(0, now)
            while True:
                h, w = self.frame(scr, self.m.texts.of(row["name"]))
                n = max(1, h - 4)
                first = max(0, min(sel - n // 2, len(picks) - n))
                for i, p in enumerate(picks[first:first + n], first):
                    self.put(scr, 2 + i - first, 1, (" * " if i == now else "   ") + p.name + " ", self.c.A_REVERSE if i == sel else 0)
                scr.refresh()
                a = self.key(scr)
                if a in ("up", "down"):
                    sel = max(0, min(len(picks) - 1, sel + (1 if a == "down" else -1)))
                elif a in ("back", "left", "quit"):
                    return
                elif a in ("enter", "right"):
                    self.m.choose(row, picks[sel])
                    return
        else:
            number = row["kind"] == "number"
            typed = self.ask(scr, row, "%g" % self.m.number(row) if number else self.m.now(row["key"]))
            if typed is None:
                return
            if not number:
                self.m.write([(row["key"], typed_text(row, typed))])
            elif not typed.strip():
                self.m.undo(row)
            elif typed_number(row, typed) is not None:
                self.m.write_number(row, typed_number(row, typed))

    def ask(self, scr, row, cur):
        """A line typed in; None on Esc."""
        c = self.c
        buf = list(cur)
        try:
            c.curs_set(1)
        except Exception:
            pass
        # Typing waits for the keyboard: in the menus' timed mode (a controller connected) get_wch raises an error
        # each time the time runs out with no key, where getch returns -1.
        scr.timeout(-1)
        try:
            while True:
                h, w = self.frame(scr, self.m.texts.of(row["name"]))
                s = "".join(buf)
                self.put(scr, 2, 1, "> " + s[-(w - 6):])
                try:
                    scr.move(2, min(w - 2, 3 + width(s[-(w - 6):])))
                except c.error:          # a terminal too small for the line
                    pass
                scr.refresh()
                try:
                    ch = scr.get_wch() if hasattr(scr, "get_wch") else scr.getch()
                except c.error:
                    continue
                if ch in (27,) or ch == "\x1b":
                    return None
                if ch in (10, 13, c.KEY_ENTER) or ch in ("\n", "\r"):
                    return "".join(buf)
                if ch in (c.KEY_BACKSPACE, 127, 8) or ch in ("\x7f", "\b"):
                    if buf:
                        buf.pop()
                elif isinstance(ch, str) and ch.isprintable():
                    buf.append(ch)
                elif isinstance(ch, int) and 32 <= ch < 127:
                    buf.append(chr(ch))
        finally:
            scr.timeout(getattr(self, "wait_ms", -1))
            try:
                c.curs_set(0)
            except Exception:
                pass


class PlainMenu:
    """Numbered menus on plain lines: for a terminal curses can't drive, and for the tests."""

    def __init__(self, model, inp=input, out=print):
        self.m, self.inp, self.out = model, inp, out

    def ask(self, prompt="> "):
        """A line typed in; None: Esc or the end of the input."""
        try:
            v = self.inp(prompt)
        except EOFError:
            return None
        return None if "\x1b" in v else v.strip()

    def pick(self, title, lines, prompt="> "):
        """The place of the line chosen; None: back."""
        self.out("")
        self.out(title)
        for i, line in enumerate(lines, 1):
            self.out("%3d  %s" % (i, line))
        a = self.ask(prompt)
        if a and a.isdigit() and 1 <= int(a) <= len(lines):
            return int(a) - 1
        return None

    def run(self):
        t = lambda: self.m.texts
        pages = self.m.table["pages"]
        while True:
            i = self.pick(t().word("Settings"), [t().of(p["name"]) for p in pages])
            if i is None:
                return
            while True:
                rows = self.m.shown_rows(pages[i])
                n = self.pick(t().of(pages[i]["name"]), ["%s: %s" % (t().of(r["name"]), self.m.shown(r)) for r in rows])
                if n is None:
                    break
                self.change(rows[n])

    def change(self, row):
        if row["kind"] == "toggle":
            self.m.step(row, 1)
        elif row["kind"] == "choice":
            picks = self.m.picks(row)
            now = self.m.at(row, picks)
            i = self.pick(self.m.texts.of(row["name"]), [("* " if k == now else "  ") + p.name for k, p in enumerate(picks)])
            if i is not None:
                self.m.choose(row, picks[i])
        else:
            v = self.ask("%s: " % self.m.texts.of(row["name"]))
            if v is None:
                return
            if row["kind"] == "text":
                self.m.write([(row["key"], typed_text(row, v))])
            elif typed_number(row, v) is not None:
                self.m.write_number(row, typed_number(row, v))


# ---- this PC's graphics card and screen ------------------------------------------------------------------------

def gpu_tier(name, mb=0):
    """0 built into the processor or very old ... 4 high end, from the card's name: the launcher's TuneRules.GpuTier
    (test_linux_settings.py holds the two together). -1: nothing known about it."""
    n = (name or "").strip()
    by_mb = 3 if mb >= 8192 else 2 if mb >= 6144 else 1 if mb >= 3072 else 0 if mb > 0 else -1
    if not n:
        return by_mb

    def has(p):
        return re.search(p, n, re.I)
    laptop, t = has(r"Laptop|Mobile|Max-Q|\b\d{3,4}M\b"), -1
    m = None
    if has(r"Custom GPU (0405|0932)|Van ?Gogh|Sephiroth"):
        return 0
    if has(r"\bArc\b"):
        m = has(r"\b([AB])(\d)(\d\d)")
        t = 1 if not m else 3 if m.group(1).upper() == "B" else {"3": 1, "5": 2}.get(m.group(2), 3)
    elif has(r"Intel"):
        t = 0
    elif has(r"Radeon\s+(\d)(\d)0M\b"):
        return 1 if has(r"Radeon\s+(\d)(\d)0M\b").group(1) >= "7" else 0
    elif has(r"Radeon(\s*\(TM\))?\s+(Graphics|Vega|R[2-7]\b)|Vega\s+\d+\s+Graphics"):
        t = 0
    elif has(r"RX\s*(\d{3,4})\s*(XT|GRE|XTX)?"):
        num = int(has(r"RX\s*(\d{3,4})").group(1))
        if num < 1000:
            t = 2 if num >= 580 or num == 480 else 1 if num >= 570 or num == 470 else 0
        elif num < 6000:
            t = 3 if num >= 5700 else 2 if num >= 5500 else 1
        elif num < 7000:
            t = 4 if num >= 6800 else 3 if num >= 6600 else 1
        elif num < 8000:
            t = 4 if num >= 7700 else 3
        else:
            t = 4 if num >= 9070 else 3
    elif has(r"\b(R[579]|HD)\s+\d"):
        t = 0
    elif has(r"RTX\s*A?(\d{2})(\d0)") and not has(r"Quadro"):
        m = has(r"RTX\s*A?(\d{2})(\d0)")
        series, model = int(m.group(1)), int(m.group(2))
        t = {20: 3 if model >= 70 else 2, 30: 4 if model >= 80 else 3 if model >= 60 else 2,
             40: 4 if model >= 70 else 3 if model >= 60 else 2}.get(series, (4 if model >= 70 else 3) if series >= 50 else 3)
    elif has(r"GTX\s*(\d{3,4})\s*(Ti|SUPER)?"):
        m = has(r"GTX\s*(\d{3,4})\s*(Ti|SUPER)?")
        num, plus = int(m.group(1)), bool(m.group(2))
        if num >= 1600:
            t = 2 if num >= 1660 or (num >= 1650 and plus) else 1 if num >= 1650 else 0
        elif num >= 1000:
            t = 3 if num >= 1080 else 2 if num >= 1060 else 1 if num == 1050 and plus else 0
        else:
            t = 1 if num >= 960 else 0
        if num == 1060 and 0 < mb < 4096:
            t = 1
        if num == 980 and plus:
            t = 2
    elif has(r"\b(GT|MX)\s*\d"):
        t = 0
    elif has(r"Quadro|RTX"):
        t = 2
    if t < 0:
        t = by_mb
    if laptop and t > 0:
        t -= 1
    if 0 < mb < 2048 and t > 0:
        t = 0
    return t


# The launcher's TuneRules.WeakCards: how fast the weaker cards draw, a GTX 1650 = 100, the first that fits
# (test_linux_settings.py holds the two together).
WEAK_CARDS = [
    (r"Custom GPU (0405|0932)|Van ?Gogh|Sephiroth", 55),
    (r"\bArc.*\bA3\d\d", 85),
    (r"\bArc\b", 55),
    (r"Iris.*Xe", 38),
    (r"Iris.*(Plus|Pro)", 18),
    (r"UHD Graphics 7[357]0", 18),
    (r"Intel", 10),
    (r"Radeon\s+8[89]0M", 62),
    (r"Radeon\s+8\d0M", 42),
    (r"Radeon\s+780M", 58),
    (r"Radeon\s+760M", 45),
    (r"Radeon\s+7\d0M", 28),
    (r"Radeon\s+680M", 50),
    (r"Radeon\s+660M", 30),
    (r"Radeon\s+6\d0M", 8),
    (r"Vega\s+1[01]", 34),
    (r"Vega\s+[89]", 28),
    (r"Vega\s+\d\b", 20),
    (r"RX\s*6[45]\d0", 95),
    (r"RX\s*5[35]\d0", 95),
    (r"RX\s*[45][78]0", 105),
    (r"RX\s*[45]60", 55),
    (r"RX\s*(540|550|640)", 30),
    (r"R9\s+([23]9\d|Fury)", 115),
    (r"R9\s+[23]8\d", 75),
    (r"R9\s+[23]7\d", 52),
    (r"R7\s+[23]6\d", 40),
    (r"R7\s+[23][45]\d", 16),
    (r"R9\s+[23]\d\d", 60),
    (r"R7\s+[23]\d\d", 22),
    (r"HD\s+79\d\d", 72),
    (r"HD\s+78\d\d", 48),
    (r"HD\s+77\d\d", 26),
    (r"\b(R[579]|HD)\s+\d", 8),
    (r"Radeon", 26),
    (r"GTX\s*1650", 100),
    (r"GTX\s*1630", 50),
    (r"GTX\s*1060", 130),
    (r"GTX\s*1050\s*Ti", 72),
    (r"GTX\s*1050", 60),
    (r"GTX\s*980M", 95),
    (r"GTX\s*970M", 75),
    (r"GTX\s*965M", 55),
    (r"GTX\s*8[78]0M", 52),
    (r"GTX\s*[89]\d0M", 38),
    (r"GTX\s*9[78]0", 130),
    (r"GTX\s*960", 75),
    (r"GTX\s*950", 60),
    (r"GTX\s*780", 100),
    (r"GTX\s*770", 78),
    (r"GTX\s*760", 64),
    (r"GTX\s*750\s*Ti", 45),
    (r"GTX\s*750", 38),
    (r"GTX\s*6[78]0", 72),
    (r"GTX\s*660", 55),
    (r"GTX\s*650\s*Ti", 40),
    (r"GTX\s*\d+", 30),
    (r"MX\s*(350|4[35]0|5\d0)", 48),
    (r"MX\s*(150|250|330)", 28),
    (r"MX\s*\d+", 18),
    (r"GT\s*1030", 28),
    (r"\bGT\s*\d", 8),
    (r"\b\d{3}MX?\b", 18),
]


def card_index(name, mb=0):
    """TuneRules.CardIndex: the card's place in that list, or by its class; 0: nothing known."""
    t = gpu_tier(name, mb)
    if t >= 2:
        return (160, 260, 450)[t - 2]
    if not (name or "").strip() and mb <= 0:
        return 0
    for pattern, index in WEAK_CARDS:
        if re.search(pattern, name or "", re.I):
            return index
    return 90 if t == 1 else 25


def first_lines(card, w, h):
    """The launcher's TuneRules.FirstLines for (name, MB): the lines the card surely has time for, no more than the screen
    has a use for. The start of Resolution on Automatic."""
    tier, index = gpu_tier(*card), card_index(*card)
    w, h = max(w, h), min(w, h)
    wide = h > 0 and w > h * 2
    if tier < 2:
        index = index * 3 // 4 if wide else index
        return "1080" if index == 0 or index >= 60 else "900" if index >= 45 else "720" if index >= 30 else "540"
    if wide:
        tier -= 1
    if h >= 2000:
        return "2160" if tier >= 4 else "1440" if tier >= 2 else "1080"
    return "1440" if h >= 1400 and tier >= 2 else "1080"


def slow_processor(root="/"):
    """Four cores or fewer, or six or fewer threads: Automatic detail is on from the start (a rough TuneRules.CpuTier)."""
    text = read_text(os.path.join(root, "proc/cpuinfo"))
    threads = len(re.findall(r"^processor\s*:", text, re.M))
    cores = set(zip(re.findall(r"^physical id\s*:\s*(\d+)", text, re.M), re.findall(r"^core id\s*:\s*(\d+)", text, re.M)))
    return 0 < threads and (threads <= 6 or 0 < len(cores) <= 4)


def run_text(*cmd):
    try:
        return subprocess.run(cmd, capture_output=True, text=True, timeout=10, errors="replace").stdout
    except (OSError, subprocess.SubprocessError):
        return ""


def this_card(root="/"):
    """(name, MB of its own or 0) of the card games run on: NVIDIA's driver, else Vulkan's list, else lspci."""
    for p in sorted(glob.glob(os.path.join(root, "proc/driver/nvidia/gpus/*/information"))):
        m = re.search(r"^Model:\s*(.+)$", read_text(p), re.M)
        if m:
            return m.group(1).strip(), 0
    mb = 0
    for p in glob.glob(os.path.join(root, "sys/class/drm/card*/device/mem_info_vram_total")):
        v = read_text(p).strip()
        mb = max(mb, int(v) >> 20 if v.isdigit() else 0)
    best = ""
    for part in re.split(r"^GPU\d+:", run_text("vulkaninfo", "--summary"), flags=re.M)[1:]:
        kind, name = re.search(r"deviceType\s*=\s*(\S+)", part), re.search(r"deviceName\s*=\s*(.+)", part)
        if name and (not best or (kind and "DISCRETE" in kind.group(1))) and not re.search("llvmpipe", name.group(1), re.I):
            best = name.group(1).strip()
    if best:
        return best, mb
    cards = re.findall(r"(?:VGA compatible controller|3D controller|Display controller): (.+)", run_text("lspci"))
    cards.sort(key=lambda c: gpu_tier(c), reverse=True)
    return (cards[0] if cards else ""), mb


def this_screen(root="/"):
    """(width, height) of the screen: the main one by xrandr, else the lowest connected (0, 0: not known)."""
    on = {}
    for p in glob.glob(os.path.join(root, "sys/class/drm/card*-*")):
        m = re.match(r"(\d+)x(\d+)", read_text(os.path.join(p, "modes")))
        if m and read_text(os.path.join(p, "status")).strip() == "connected":
            on[os.path.basename(p).split("-", 1)[1]] = (int(m.group(1)), int(m.group(2)))
    if len(on) > 1:
        m = re.search(r"^(\S+) connected primary", run_text("xrandr", "--query"), re.M)
        if m and m.group(1) in on:
            return on[m.group(1)]
    return min(on.values(), key=lambda s: min(s)) if on else (0, 0)


def this_rate(root="/"):
    """The pictures a second of the main screen by xrandr, 0: not known."""
    best = 0
    for part in re.split(r"^(?=\S+ connected)", run_text("xrandr", "--query"), flags=re.M)[1:]:
        m = re.search(r"\s(\d+(?:\.\d+)?)\*", part)
        if m and (not best or " primary" in part.split("\n")[0]):
            best = int(float(m.group(1)) + 0.5)
    return best


def first_start(model, new, slow=None):
    """setup.sh after a build: how many lines this graphics card starts with (the launcher's Care.First); on a new install
    with weak graphics also fewer things to draw and no anti-aliasing. Nothing over a choice of the player's or the Steam
    Deck settings. What it says; "" for nothing done."""
    if model.pc.deck or model.deck_file() or any(model.file.get(k)[0] for k in ("LD_RES_TARGET", "LD_RES_SCALE", "LD_RES_FIRST", "GT5_DETAIL")):
        return ""
    card = model.pc.card
    lines, index = first_lines(card, *model.pc.screen), card_index(*card)
    want = [("LD_RES_FIRST", lines)]
    if new:
        if 0 < index < 25:
            want += model.rows["quality"]["values"][0]["sets"]
        if 0 < index < 45:
            want += [("LD_AA", "off"), ("LD_ANISO", "4")]
        if slow_processor() if slow is None else slow:
            want.append(("GT5_AUTO_DETAIL", "1"))
    model.write([(k, v) for k, v in want if not model.file.get(k)[0]])
    return "%s: %sp" % (card[0] or "?", lines)


# ---- start ------------------------------------------------------------------------------------------------------

def main(argv=None):
    import argparse
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--gt5", default=os.path.dirname(HERE), help="the GT5 folder (default: the one this file is in)")
    ap.add_argument("--lang", help="en zh es pt-br fr it de ru (default: the game's language)")
    ap.add_argument("--plain", action="store_true", help="numbered menus instead of the full-screen one")
    ap.add_argument("--list", action="store_true", help="every row, its value and its name in settings.sh")
    ap.add_argument("--get", metavar="NAME")
    ap.add_argument("--set", metavar="NAME=VALUE", action="append")
    ap.add_argument("--deck", choices=("on", "off"), help="the Steam Deck settings on or off")
    ap.add_argument("--first", nargs="?", const="old", choices=("old", "new"), help="setup.sh: what suits this graphics card")
    a = ap.parse_args(argv)
    for stream in (sys.stdout, sys.stderr):
        try:      # a terminal that can't show a letter gets an escape for it, not a crash
            stream.reconfigure(errors="backslashreplace")
        except (AttributeError, ValueError):
            pass
    model = Model(a.gt5)
    if a.lang:
        model.texts = Texts(model.table, a.lang)
    if a.first:
        said = first_start(model, a.first == "new")
        if said:
            print(said)
        return 0
    if a.get:
        print("%s=%s (%s)" % ((a.get,) + model.value(a.get)))
        return 0
    if a.set or a.deck:
        for s in a.set or []:
            k, eq, v = s.partition("=")
            if not eq or not NAME.match(k) or any(unicodedata.category(c) == "Cc" for c in v):
                # a name bash can't export (the line would fail each start) or a line break in the value
                print("--set wants NAME=VALUE (letters, digits and _ in the name, the value on one line): " + s)
                return 2
            model.write([(k, v)])
            print("%s=%s (%s)" % ((k,) + model.value(k)))
        if a.deck:
            model.turn(model.rows["deck"], a.deck == "on")
            print("Steam Deck: %s" % a.deck)
        return 0
    if a.list:
        t = model.texts
        for p in model.table["pages"]:
            print(t.of(p["name"]))
            for r in model.shown_rows(p):
                keys = [r["key"]] if r.get("key") else [k for k, _ in model.picks(r)[0].sets if not k.startswith("GT5_LOOK_")][:9]
                name, shown = t.of(r["name"]), model.shown(r)
                print("  %s%s%s%s%s" % (name, " " * max(1, 32 - width(name)), shown, " " * max(1, 24 - width(shown)), " ".join(keys)))
        return 0
    curses_mod = None
    if not a.plain and sys.stdin.isatty() and sys.stdout.isatty():
        try:
            import curses as curses_mod
        except ImportError:
            curses_mod = None
    if curses_mod is None:
        try:
            PlainMenu(model).run()
        except KeyboardInterrupt:      # Ctrl-C: every change is saved already
            print()
        return 0
    import locale
    try:
        locale.setlocale(locale.LC_ALL, "")
    except locale.Error:
        # LANG names a language this system (or distrobox container) doesn't have installed: the letters as UTF-8
        # anyway, else the C library's own (put() shows ? for what that can't draw)
        try:
            locale.setlocale(locale.LC_CTYPE, "C.UTF-8")
        except locale.Error:
            pass
    os.environ.setdefault("ESCDELAY", "25")
    pad = Pad()
    try:
        curses_mod.wrapper(CursesMenu(model, curses_mod, pad).run)
    except KeyboardInterrupt:          # Ctrl-C: every change is saved already; curses has put the terminal back
        pass
    except curses_mod.error as e:
        # A terminal curses can't drive (TERM names one this system has no description of, e.g. xterm-kitty over
        # ssh: "setupterm: could not find terminal"): the numbered menus instead. Changes made so far are saved.
        print("curses: %s" % e)
        try:
            PlainMenu(model).run()
        except KeyboardInterrupt:
            print()
    finally:
        pad.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
