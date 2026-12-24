#!/usr/bin/env python3
"""GT5 Recomp settings on Linux and the Steam Deck: the Windows launcher's setting pages, in a terminal.

    bash GT5/play.sh settings              (or: python3 GT5/linux/settings_menu.py)
    python3 GT5/linux/settings_menu.py --list                 every setting, its value and where it comes from
    python3 GT5/linux/settings_menu.py --get PS3_VIDEO_MODE
    python3 GT5/linux/settings_menu.py --set GT5_SPEED=30     (--set NAME= : back to play.sh's / the game's own)
    python3 GT5/linux/settings_menu.py --deck on|off          the Steam Deck settings (GT5_PRESET=deck)
    python3 GT5/linux/settings_menu.py --first                a new install (setup.sh): Resolution for this screen and card
    python3 GT5/linux/settings_menu.py --plain                numbered menus instead of the full-screen one

What it writes: GT5/settings.sh, the file play.sh reads after its own lines ("export NAME=value", one a line). Each
change is written at once, as the launcher does; lines of your own in that file stay where they are. The pages, rows,
choices and texts come from settings_pages.json beside this file, which linux_settings_gen.py makes from the Windows
launcher's own pages. As there, a page shows what most people change; the rest is under its More (which pages have it
open is remembered: GT5_LAUNCHER_MORE). Rows the Linux build doesn't use are last there, greyed with the reason.

Keys: arrows, Enter, Esc (or Backspace), Q. A controller works too where Linux lets this program read it
(/dev/input/js*): D-pad or left stick, A, B, Start. Needs only Python 3 (curses for the full-screen menu; without it,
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


# ---- texts ------------------------------------------------------------------------------------------------------

def read_lang(path):
    """GT5/lang/<code>.txt: "English<TAB>translation" lines; \\n and \\t inside a text (gen_lang.py's format)."""
    out = {}
    try:
        with open(path, encoding="utf-8-sig") as f:
            text = f.read()
    except OSError:
        return out

    def unesc(s):
        return re.sub(r"\\(.)", lambda m: {"n": "\n", "t": "\t", "\\": "\\"}.get(m.group(1), "\\" + m.group(1)), s)
    for line in text.split("\n"):
        line = line.rstrip("\r")
        if line and not line.startswith("#") and "\t" in line:
            en, tr = line.split("\t", 1)
            out[unesc(en)] = unesc(tr)
    return out


def system_lang(env=None):
    env = os.environ if env is None else env
    for k in ("LC_ALL", "LC_MESSAGES", "LANG", "LANGUAGE"):
        v = (env.get(k) or "").lower()
        if not v or v in ("c", "posix") or v.startswith("c."):
            continue
        if v.startswith("zh"):
            return "zh"
        if v.startswith("pt"):
            return "pt-br"
        for code in ("es", "fr", "it", "de", "en"):
            if v.startswith(code):
                return code
        return "en"
    return "en"


class Texts:
    def __init__(self, table, lang, lang_dir):
        self.ui = table["ui"]
        self.lang = lang if lang in [c for c, _ in table["langs"]] else "en"
        self.tr = read_lang(os.path.join(lang_dir, self.lang + ".txt")) if self.lang not in ("en", "zh") else {}

    def t(self, d, *args):
        """A text of the table ({"en", "zh"} or {"ui": key}) in the chosen language; {0} filled in."""
        if not d:
            return ""
        if "ui" in d:
            u = self.ui.get(d["ui"], {})
            s = u.get(self.lang) or u.get("en", d["ui"])
        else:
            en = d.get("en", "")
            s = (d.get("zh") or en) if self.lang == "zh" else en if self.lang == "en" else (self.tr.get(en) or en)
        if args:
            s = s.replace("{0}", str(args[0]))
        return s

    def u(self, key, *args):
        return self.t({"ui": key}, *args)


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
        """Replace the key's lines with this one (None: remove them), at the first one's place, else at the end."""
        at, keep = None, []
        for l in self.lines:
            p = self._parse(l)
            if p and p[1] == key:
                if at is None:
                    at = len(keep)
                continue
            keep.append(l)
        if line is not None:
            if at is None:
                if not keep:
                    keep.append(HEADER)
                keep.append(line)
            else:
                keep.insert(at, line)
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


# ---- the model --------------------------------------------------------------------------------------------------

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
    try:
        with open(os.path.join(gt5_dir, "logs", "play.err"), encoding="utf-8", errors="replace") as f:
            head = f.read(4096)
    except OSError:
        return False
    return PLAY_DECK_NOTE in (line.strip() for line in head.splitlines())


def build_options(gt5_dir):
    """What setup.sh built in (GT5/build-linux/CMakeCache.txt), as play.sh reads it."""
    cache = read_text(os.path.join(gt5_dir, "build-linux", "CMakeCache.txt"))
    return {"detail": bool(re.search(r"^GT5_LINUX_DETAIL:[A-Z]*=ON", cache, re.M)),
            "native": bool(re.search(r"^GT5_PPU_NATIVE:[A-Z]*=ON", cache, re.M))}


def lan_addresses():
    addrs = []
    try:
        out = subprocess.run(["hostname", "-I"], capture_output=True, text=True, timeout=3).stdout
        addrs = [a for a in out.split() if re.match(r"^\d+\.\d+\.\d+\.\d+$", a) and not a.startswith(("127.", "169.254."))]
    except (OSError, subprocess.SubprocessError):
        pass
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


class Model:
    def __init__(self, gt5_dir, table=None, deck=None, options=None, addresses=None, deck_arg=None):
        self.gt5_dir = gt5_dir
        # the last start was play.sh deck (started_with_deck): the rows show what it used
        self.deck_arg = started_with_deck(gt5_dir) if deck_arg is None else deck_arg
        if table is None:
            with open(TABLE, encoding="utf-8") as f:
                table = json.load(f)
        self.table = table
        self.file = SettingsFile(os.path.join(gt5_dir, "settings.sh"))
        self.is_deck = is_steam_deck() if deck is None else deck
        self.options = build_options(gt5_dir) if options is None else options
        self._addresses = addresses
        self.rows = {}
        for p in table["pages"]:
            for it in p["items"]:
                if "key" in it:
                    self.rows.setdefault(it["key"], it)
        lad = table.get("detail_ladder") or {}
        self.ladder = lad if lad.get("steps") else None

    # values
    def deck_file(self):
        return self.file.get("GT5_PRESET")[1] == "deck"

    def deck_on(self):
        """The Steam Deck block fills the rows: GT5_PRESET=deck in settings.sh, or the last start was play.sh deck."""
        return self.deck_file() or self.deck_arg

    def deck_by_arg_only(self):
        """On only because the last start was play.sh deck: said at the top and under the Steam Deck row."""
        return self.deck_arg and not self.deck_file()

    def base(self, key):
        """(value, source) without a line of the file: the Steam Deck block's, play.sh's, or the game's own."""
        if key != "GT5_PRESET" and self.deck_on() and key in self.table.get("deck", {}):
            return self.table["deck"][key], "deck"
        if key in self.table.get("play_sh", {}):
            return self.table["play_sh"][key], "play.sh"
        return (self.own_lines() if key == "LD_RES_TARGET" else ""), "game"

    def own_lines(self):
        """The resolution with nothing chosen: the video mode's own lines (play.sh starts in 720)."""
        v = self.value("PS3_VIDEO_MODE")[0]
        return v if v.isdigit() else "1080"

    def value(self, key):
        """(value, source): source is "file", "deck", "play.sh" or "game"."""
        state, v = self.file.get(key)
        if state == "set":
            return v, "file"
        if state == "unset":
            b, src = self.base(key)
            return (b, src) if src == "deck" else ("", "file")
        return self.base(key)

    # which pages have their More open: their names with commas, as the launcher keeps it ("detail": the Performance
    # page's name before 22 Dec 2026)
    def more_ids(self):
        return ["performance" if x == "detail" else x for x in self.file.get("GT5_LAUNCHER_MORE")[1].split(",") if x]

    def more_open(self, page):
        return page["id"] in self.more_ids()

    def more_turn(self, page):
        self.file.reload()
        ids = self.more_ids()
        ids = [x for x in ids if x != page["id"]] if page["id"] in ids else ids + [page["id"]]
        self.file.put("GT5_LAUNCHER_MORE", "export GT5_LAUNCHER_MORE=" + ",".join(ids) if ids else None)
        self.file.save()

    def page_items(self, page):
        """The page's lines now: the main rows, then {"turn": True} (More), then the rest when it is open."""
        main = [it for it in page["items"] if not it.get("more")]
        rest = [it for it in page["items"] if it.get("more")]
        if not rest:
            return main
        return main + [{"turn": True}] + (rest if self.more_open(page) else [])

    def usable(self, item):
        lin = item.get("linux", "yes")
        return lin == "yes" or (lin in ("detail", "native") and self.options.get(lin))

    def set(self, key, value, save=True, sync=True):
        """Write one setting: the play.sh / game value back = its line goes; "" over a play.sh value = unset."""
        value = value.strip()
        item = self.rows.get(key, {})
        if item.get("kind") == "number" and value != "" and "default" in item:
            try:
                if float(value) == float(item["default"]):
                    value = ""
            except ValueError:
                pass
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
        if sync and self.ladder and key != self.ladder["key"]:
            self.detail_sync()
        if save:
            self.file.save()

    # the Detail ladder (the launcher's DetailHolds / DetailApply / DetailSync)
    def _ladder_rows(self):
        for row in self.ladder["table"]:
            item = self.rows.get(row[0])
            if item is not None and item.get("linux") == "no":     # nothing on Linux: left alone
                continue
            yield row

    def _stored(self, key, v=None):
        v = (self.value(key)[0] if v is None else v).strip()
        if key == "LD_RES_TARGET" and v == self.own_lines():
            return ""
        return "" if (key, v) in (("PS3_DETAIL_DIST", "100"), ("LD_REFLECTIONS", "auto")) else v

    def detail_holds(self, step):
        for row in self._ladder_rows():
            row = [row[0]] + [x if x == "^" else self._stored(row[0], x) for x in row[1:]]
            cur, want = self._stored(row[0]), row[1 + step]
            if want == "^":
                if any(x not in ("", "^") and x == cur for x in row[1:]):
                    return False
            elif cur != want:
                return False
        return True

    def detail_apply(self, step):
        for row in self._ladder_rows():
            row = [row[0]] + [x if x == "^" else self._stored(row[0], x) for x in row[1:]]
            cur, want = self._stored(row[0]), row[1 + step]
            if want == "^":
                if any(x not in ("", "^") and x == cur for x in row[1:]):
                    self.set(row[0], "", save=False, sync=False)
            elif cur != want:
                self.set(row[0], want, save=False, sync=False)

    def detail_sync(self):
        """A step the player picked whose settings no longer all hold becomes Custom. Only a step in the file: with
        none (Original), play.sh's and the Steam Deck block's values would make it Custom for no reason."""
        key = self.ladder["key"]
        cur, src = self.value(key)
        if src == "file" and cur in self.ladder["steps"] and not self.detail_holds(self.ladder["steps"].index(cur)):
            self.set(key, "custom", save=False, sync=False)

    def choose(self, key, value):
        """A change from the menu: a Detail step also writes its settings. The file is read again first, so that a
        line changed meanwhile (an editor, setup.sh --deck) is not written back as it was when the menu opened."""
        self.file.reload()
        if self.ladder and key == self.ladder["key"] and value in self.ladder["steps"]:
            self.set(key, value, save=False, sync=False)
            self.detail_apply(self.ladder["steps"].index(value))
            self.file.save()
        else:
            self.set(key, value)

    def choices(self, item, texts):
        """[(value, label)] of a list row."""
        src = item.get("choices_from")
        if src == "ui_langs":
            return [("", texts.u("lang_system"))] + [(c, n) for c, n in self.table["langs"]]
        if src == "lan_addresses":
            if self._addresses is None:     # once: the rows are drawn again up to 10 times a second
                self._addresses = lan_addresses()
            return [(a, a) for a in self._addresses] or [("", texts.u("no_address"))]
        out = []
        for c in item.get("choices", []):
            lab = texts.t(c["label"], c["arg"]) if "arg" in c else texts.t(c["label"])
            out.append((c["value"], lab))
        return out

    def shown(self, item, texts, v=None):
        """The value as the row shows it (v: that value instead of the current one)."""
        if v is None:
            v = self.value(item["key"])[0]
            if item.get("deck") and self.deck_by_arg_only():
                return texts.u("deck_by_arg")       # on at the last start, by play.sh deck, whatever the row's line
        if item["key"] == "LD_RES_TARGET" and v == "":
            v = self.own_lines()
        kind = item["kind"]
        if kind == "tick":
            return texts.u("on") if v == item.get("on", "1") else texts.u("off")
        if kind == "list":
            ch = self.choices(item, texts)
            if v not in [cv for cv, _ in ch]:
                v = self._stored(item["key"], v)     # another way to write one of them
            for cv, lab in ch:
                if cv == v:
                    return lab
            if v == "" and ch and not item.get("choices_from"):      # not set, and no choice for that: the first one
                return ch[0][1]
            if self.ladder and item["key"] == self.ladder["key"] and v == "custom":
                return texts.u("custom")
            return v if v else texts.u("not_set")
        if kind == "number":
            if v == "":
                d = item.get("default")
                v = ("%g" % d) if isinstance(d, (int, float)) else ""
            return (v + " " + item.get("unit", "")).strip()
        return v

    def note(self, item, texts):
        """The lines under a row: why it is greyed, where its value comes from."""
        out = []
        lin = item.get("linux", "yes")
        if lin == "no":
            out.append(texts.u("why_" + (item.get("why") or "windows")))
        elif lin in ("detail", "native") and not self.options.get(lin):
            out.append(texts.u("needs_full"))
        if item.get("deck") and self.deck_by_arg_only():
            out.append(texts.u("deck_arg"))
        v, src = self.value(item["key"])
        if src == "deck":
            out.append(texts.u("deck_value", self.shown(item, texts)))
        elif src == "play.sh" and v:
            out.append(texts.u("playsh_value", self.shown(item, texts)))
        return out

    def deck_note(self, item, texts):
        """Under the Steam Deck row: what it sets."""
        return [texts.u("deck_sets") + " " + self.deck_list(texts)] if item.get("deck") else []

    def deck_list(self, texts):
        """What the Steam Deck settings set (play.sh's deck block), as the rows name it."""
        parts = []
        for key, v in self.table.get("deck", {}).items():
            row = self.rows.get(key)
            if row is None:
                parts.append("%s=%s" % (key, v))
            else:
                parts.append("%s: %s" % (texts.t(row["label"]), self.shown(row, texts, v)))
        return "; ".join(parts)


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


def wrap(s, w):
    lines = []
    for para in s.split("\n"):
        cur = ""
        for word in para.split(" "):
            cand = (cur + " " + word) if cur else word
            if width(cand) <= w:
                cur = cand
                continue
            if cur:
                lines.append(cur)
            while width(word) > w:
                lines.append(clip(word, w))
                word = word[len(clip(word, w)):]
            cur = word
        lines.append(cur)
    return lines


class Rows:
    """One page as lines: headings, settings and the More switch; the last two can be selected."""

    def __init__(self, model, texts, page):
        self.model, self.texts, self.page = model, texts, page
        self.items = model.page_items(page)
        self.sel = next((i for i, it in enumerate(self.items) if "heading" not in it), 0)

    def turn(self):
        self.model.more_turn(self.page)
        self.items = self.model.page_items(self.page)

    def move(self, d):
        i = self.sel
        while 0 <= i + d < len(self.items):
            i += d
            if "heading" not in self.items[i]:
                self.sel = i
                return


def step_choice(model, texts, item, d):
    """Left / right on a row: the next choice, a tick turned, a number stepped. False when it can't change."""
    if not model.usable(item):
        return False
    key, kind = item["key"], item["kind"]
    if kind == "tick":
        v = model.value(key)[0]
        model.choose(key, "" if v == item.get("on", "1") else item.get("on", "1"))
    elif kind == "list":
        ch = [v for v, _ in model.choices(item, texts)]
        if not ch:
            return False
        cur = model.value(key)[0]
        if cur not in ch:
            cur = model._stored(key)
        i = ch.index(cur) if cur in ch else (-1 if d > 0 else 0)
        model.choose(key, ch[(i + d) % len(ch)])
    elif kind == "number":
        v = model.value(key)[0]
        try:
            cur = float(v) if v != "" else float(item.get("default", 0))
        except ValueError:
            cur = float(item.get("default", 0))
        nv = min(float(item.get("max", cur + 1e9)), max(float(item.get("min", cur - 1e9)), cur + d * float(item.get("step", 1))))
        dec = int(item.get("decimals", 0) or 0)
        model.choose(key, ("%." + str(dec) + "f") % nv if dec else str(int(round(nv))))
    else:
        return False
    return True


def number_text(item, typed):
    """A typed number as the row stores it (kept within its min and max, with its decimals, as the launcher's box
    does); "" stays "" (not set). None: not a number."""
    typed = typed.strip().replace(",", ".")
    if typed == "":
        return ""
    try:
        x = float(typed)
    except ValueError:
        return None
    if x != x or x in (float("inf"), float("-inf")):
        return None
    x = min(float(item.get("max", x)), max(float(item.get("min", x)), x))
    dec = int(item.get("decimals", 0) or 0)
    return ("%." + str(dec) + "f") % x if dec else str(int(round(x)))


def clean_text(item, v):
    v = "".join(c for c in v if c != '"' and unicodedata.category(c) != "Cc")
    if item.get("plain"):
        v = "".join(c for c in v if c.isascii() and (c.isalnum() or c in " -_"))
    return v.strip()[: int(item.get("max", 240))]


class CursesMenu:
    def __init__(self, model, texts, curses_mod, pad=None):
        self.m, self.t, self.c = model, texts, curses_mod
        self.pad = pad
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
        rows = None
        while True:
            if rows is None:
                self.draw_pages(scr)
            else:
                self.draw_rows(scr, rows)
            a = self.key(scr)
            if a is None:
                continue
            if a == "quit":
                return
            if rows is None:
                if a == "up":
                    self.page_sel = max(0, self.page_sel - 1)
                elif a == "down":
                    self.page_sel = min(len(self.pages) - 1, self.page_sel + 1)
                elif a in ("enter", "right"):
                    rows = Rows(self.m, self.t, self.pages[self.page_sel])
                elif a == "back":
                    return
            else:
                it = rows.items[rows.sel] if rows.items else None
                if a == "up":
                    rows.move(-1)
                elif a == "down":
                    rows.move(1)
                elif a == "pgup":
                    for _ in range(10):
                        rows.move(-1)
                elif a == "pgdn":
                    for _ in range(10):
                        rows.move(1)
                elif a == "back":
                    rows = None
                elif it is not None and "turn" in it:
                    if a == "enter" or a in ("left", "right") and (a == "right") != self.m.more_open(rows.page):
                        rows.turn()
                elif it is not None and "key" in it:
                    if a in ("left", "right"):
                        if not step_choice(self.m, self.t, it, -1 if a == "left" else 1):
                            c.beep()
                    elif a == "enter":
                        self.change(scr, it)
                    if it["key"] == "GT5_LAUNCHER_LANG":
                        self.relang()
                        rows = Rows(self.m, self.t, self.pages[self.page_sel])

    def relang(self):
        lang = self.m.value("GT5_LAUNCHER_LANG")[0] or system_lang()
        self.t = Texts(self.m.table, lang, self.t_dir())

    def t_dir(self):
        return os.path.join(self.m.gt5_dir, "lang")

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
                ord("q"): "quit", ord("Q"): "quit", c.KEY_PPAGE: "pgup", c.KEY_NPAGE: "pgdn",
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
                    scr.addstr(y, x, s.encode("ascii", "replace").decode("ascii"), attr)
                except (UnicodeError, self.c.error):
                    pass
            except self.c.error:
                pass

    def frame(self, scr, title):
        scr.erase()
        h, w = scr.getmaxyx()
        self.put(scr, 0, 0, self.t.u("title") + "  -  " + title, self.c.A_BOLD)
        foot = [self.t.u("keys")]
        if self.pad and self.pad.fds:
            foot.append(self.t.u("pad_keys"))
        for i, line in enumerate(foot):
            self.put(scr, h - len(foot) + i, 0, line, self.c.A_DIM)
        return h, w, len(foot)

    def draw_pages(self, scr):
        h, w, nf = self.frame(scr, "")
        y = 2
        for line in wrap(self.t.u("saved_note"), w - 2):
            self.put(scr, y, 0, line)
            y += 1
        if not (self.m.options.get("detail") and self.m.options.get("native")):
            self.put(scr, y, 0, self.t.u("build_std"), self.c.A_DIM)
            y += 1
        if self.m.is_deck and not self.m.deck_on():
            for line in wrap(self.t.u("deck_suggest"), w - 2):
                self.put(scr, y, 0, line, self.c.A_BOLD)
                y += 1
        if self.m.deck_by_arg_only():
            for line in wrap(self.t.u("deck_arg"), w - 2):
                self.put(scr, y, 0, line, self.c.A_BOLD)
                y += 1
        y += 1
        for i, p in enumerate(self.pages):
            self.put(scr, y + i, 2, self.t.t(p["title"]), self.c.A_REVERSE if i == self.page_sel else 0)
        scr.refresh()

    def row_text(self, it, lw, w):
        star = "*" if it.get("linux") in ("detail", "native") and not self.m.options.get(it["linux"]) else " "
        label = clip(self.t.t(it["label"]), lw - 3)
        pad = " " * max(1, lw - width(label) - 1)
        val = self.m.shown(it, self.t)
        if it.get("linux") == "no":
            val = self.t.u("not_linux")
        return star + " " + label + pad + clip(val, max(1, w - lw - 3))

    def draw_rows(self, scr, rows):
        h, w, nf = self.frame(scr, self.t.t(rows.page["title"]))
        it = rows.items[rows.sel] if rows.items else None
        notes = []
        if it is not None and "key" in it:
            notes = [x for line in self.m.note(it, self.t) for x in wrap(line, w - 2)]
            notes += [x for x in wrap(self.t.t(it.get("help")), w - 2) if x][: max(0, 6 - len(notes))]
            notes += [x for line in self.m.deck_note(it, self.t) for x in wrap(line, w - 2)]
            notes = notes[: max(1, h - nf - 6)]      # a few rows stay on a small screen
        top, bottom = 2, h - nf - len(notes) - 2
        n = max(1, bottom - top)
        first = max(0, min(rows.sel - n // 2, len(rows.items) - n))
        lw = min(48, max(24, w // 2))
        for i, row in enumerate(rows.items[first:first + n]):
            idx = first + i
            if "heading" in row:
                self.put(scr, top + i, 0, self.t.t(row["heading"]), self.c.A_BOLD | self.c.A_UNDERLINE)
                continue
            attr = self.c.A_REVERSE if idx == rows.sel else 0
            if "turn" in row:
                self.put(scr, top + i, 0, ("- " if self.m.more_open(rows.page) else "+ ") + self.t.u("more"), attr)
                continue
            if not self.m.usable(row):
                attr |= self.c.A_DIM
            self.put(scr, top + i, 0, self.row_text(row, lw, w), attr)
        for i, line in enumerate(notes):
            self.put(scr, bottom + 1 + i, 0, line, self.c.A_DIM if i else 0)
        scr.refresh()

    def change(self, scr, it):
        if not self.m.usable(it):
            self.c.beep()
            return
        kind = it["kind"]
        if kind == "tick":
            step_choice(self.m, self.t, it, 1)
            return
        if kind == "list":
            ch = self.m.choices(it, self.t) + [("\0other", self.t.u("other"))]
            cur = self.m.value(it["key"])[0]
            sel = next((i for i, (v, _) in enumerate(ch) if v == cur), 0)
            while True:
                h, w, nf = self.frame(scr, self.t.t(it["label"]))
                n = max(1, h - nf - 3)
                first = max(0, min(sel - n // 2, len(ch) - n))
                for i, (v, lab) in enumerate(ch[first:first + n]):
                    mark = "*" if v == cur else " "
                    self.put(scr, 2 + i, 0, mark + " " + lab, self.c.A_REVERSE if first + i == sel else 0)
                scr.refresh()
                a = self.key(scr)
                if a == "up":
                    sel = max(0, sel - 1)
                elif a == "down":
                    sel = min(len(ch) - 1, sel + 1)
                elif a in ("back", "quit"):
                    return
                elif a in ("enter", "right"):
                    v = ch[sel][0]
                    if v == "\0other":
                        typed = self.ask(scr, it, cur)
                        if typed is not None:
                            self.m.choose(it["key"], typed)
                    else:
                        self.m.choose(it["key"], v)
                    return
        typed = self.ask(scr, it, self.m.value(it["key"])[0])
        if typed is None:
            return
        if kind == "number":
            typed = number_text(it, typed)
            if typed is None:
                self.c.beep()
                return
            self.m.choose(it["key"], typed)
        else:
            self.m.choose(it["key"], clean_text(it, typed))

    def ask(self, scr, it, cur):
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
                h, w, nf = self.frame(scr, self.t.t(it["label"]))
                for i, line in enumerate(wrap(self.t.u("type_value"), w - 2)):
                    self.put(scr, 2 + i, 0, line)
                s = "".join(buf)
                self.put(scr, 5, 0, "> " + s[-(w - 4):])
                try:
                    scr.move(5, min(w - 2, 2 + width(s[-(w - 4):])))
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

    def __init__(self, model, texts, inp=input, out=print):
        self.m, self.t, self.inp, self.out = model, texts, inp, out

    def ask(self, prompt):
        try:
            return self.inp(prompt).strip()
        except EOFError:
            return "q"

    def ask_value(self, prompt):
        """A value typed in; None (keep the setting as it is) on Esc or the end of the input, where ask's "q" would
        be written as the value."""
        try:
            v = self.inp(prompt)
        except EOFError:
            return None
        return None if "\x1b" in v else v.strip()

    def run(self):
        pages = self.m.table["pages"]
        while True:
            self.out("")
            self.out(self.t.u("title"))
            self.out(self.t.u("saved_note"))
            if self.m.is_deck and not self.m.deck_on():
                self.out(self.t.u("deck_suggest"))
            if self.m.deck_by_arg_only():
                self.out(self.t.u("deck_arg"))
            for i, p in enumerate(pages, 1):
                self.out("%3d  %s" % (i, self.t.t(p["title"])))
            a = self.ask("> ")
            if a.lower() in ("q", ""):
                return
            if a.isdigit() and 1 <= int(a) <= len(pages):
                if self.page(pages[int(a) - 1]) == "quit":
                    return

    def page(self, page):
        while True:
            self.out("")
            self.out("== " + self.t.t(page["title"]))
            num = []
            for it in self.m.page_items(page):
                if "heading" in it:
                    self.out("     -- " + self.t.t(it["heading"]))
                    continue
                num.append(it)
                if "turn" in it:
                    self.out("%3d  %s %s" % (len(num), "-" if self.m.more_open(page) else "+", self.t.u("more")))
                    continue
                val = self.t.u("not_linux") if it.get("linux") == "no" else self.m.shown(it, self.t)
                star = "*" if it.get("linux") in ("detail", "native") and not self.m.options.get(it["linux"]) else " "
                self.out("%3d%s %s: %s" % (len(num), star, self.t.t(it["label"]), val))
            a = self.ask("> ")
            if a.lower() == "q":
                return "quit"
            if a == "":
                return None
            if a.isdigit() and 1 <= int(a) <= len(num):
                if "turn" in num[int(a) - 1]:
                    self.m.more_turn(page)
                else:
                    self.change(num[int(a) - 1])

    def change(self, it):
        for line in self.m.note(it, self.t):
            self.out("    " + line)
        if it.get("help"):
            self.out("    " + self.t.t(it["help"]))
        for line in self.m.deck_note(it, self.t):
            self.out("    " + line)
        if not self.m.usable(it):
            return
        kind = it["kind"]
        if kind == "tick":
            step_choice(self.m, self.t, it, 1)
            return
        if kind == "list":
            ch = self.m.choices(it, self.t)
            for i, (v, lab) in enumerate(ch, 1):
                self.out("    %3d  %s" % (i, lab))
            self.out("    %3d  %s" % (len(ch) + 1, self.t.u("other")))
            a = self.ask("    > ")
            if a.isdigit() and 1 <= int(a) <= len(ch):
                self.m.choose(it["key"], ch[int(a) - 1][0])
            elif a.isdigit() and int(a) == len(ch) + 1:
                self.out("    " + self.t.u("type_value"))
                v = self.ask_value("    > ")
                if v is not None:
                    self.m.choose(it["key"], clean_text(it, v))
            return
        self.out("    " + self.t.u("type_value"))
        v = self.ask_value("    > ")
        if v is None:
            return
        if kind == "number":
            v = number_text(it, v)
            if v is None:
                return
            self.m.choose(it["key"], v)
        else:
            self.m.choose(it["key"], clean_text(it, v))


# ---- a new install: the resolution for this screen and card ------------------------------------------------------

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


def first_lines(tier, w, h):
    """The launcher's TuneRules.FirstLines: the screen's own height when the card is surely strong enough. A card built
    into the processor (or one nothing is known about) stays at the 720 lines play.sh starts with: ""."""
    w, h = max(w, h), min(w, h)
    if tier < 1 or h < 1:
        return ""
    if w > h * 2:
        tier -= 1
    if h >= 2000:
        return "2160" if tier >= 4 else "1440" if tier >= 2 else "1080"
    return "1440" if h >= 1400 and tier >= 2 else "1080" if h >= 1000 else ""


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


def first_start(model, card=None, screen=None):
    """setup.sh after the first build: Resolution at the screen's own height when the card is strong enough. Only where
    nothing about it was chosen yet, and never over the Steam Deck settings. The line it wrote, "" for none."""
    if model.is_deck or model.deck_file() or any(model.file.get(k)[0] for k in ("LD_RES_TARGET", "LD_RES_SCALE", "PS3_VIDEO_MODE", "GT5_DETAIL")):
        return ""
    card = this_card() if card is None else card
    screen = this_screen() if screen is None else screen
    lines = first_lines(gpu_tier(*card), *screen)
    if not lines:
        return ""
    model.set("LD_RES_TARGET", lines)
    return "Resolution: %s (%dx%d, %s). Another one: bash GT5/play.sh settings" % (
        "4K" if lines == "2160" else lines + "p", screen[0], screen[1], card[0])


# ---- start ------------------------------------------------------------------------------------------------------

def main(argv=None):
    import argparse
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--gt5", default=os.path.dirname(HERE), help="the GT5 folder (default: the one this file is in)")
    ap.add_argument("--lang", help="en zh es pt-br fr it de (default: the Language setting, else the system's)")
    ap.add_argument("--plain", action="store_true", help="numbered menus instead of the full-screen one")
    ap.add_argument("--list", action="store_true", help="every setting, its value and where it comes from")
    ap.add_argument("--get", metavar="NAME")
    ap.add_argument("--set", metavar="NAME=VALUE", action="append")
    ap.add_argument("--deck", choices=("on", "off"), help="the Steam Deck settings on or off")
    ap.add_argument("--first", action="store_true", help="a new install: Resolution for this screen and graphics card")
    a = ap.parse_args(argv)
    for stream in (sys.stdout, sys.stderr):
        try:      # a terminal that can't show a letter gets an escape for it, not a crash
            stream.reconfigure(errors="backslashreplace")
        except (AttributeError, ValueError):
            pass
    model = Model(a.gt5)
    if a.first:
        said = first_start(model)
        if said:
            print(said)
        return 0
    lang = a.lang or model.value("GT5_LAUNCHER_LANG")[0] or system_lang()
    texts = Texts(model.table, lang, os.path.join(a.gt5, "lang"))
    if a.get:
        v, src = model.value(a.get)
        print("%s=%s (%s)" % (a.get, v, src))
        return 0
    if a.set or a.deck:
        for s in (a.set or []) + (["GT5_PRESET=" + ("deck" if a.deck == "on" else "")] if a.deck else []):
            if "=" not in s:
                print("--set wants NAME=VALUE: " + s)
                return 2
            k, v = s.split("=", 1)
            if not NAME.match(k) or any(unicodedata.category(c) == "Cc" for c in v):
                # a name bash can't export (the line would fail each start) or a line break in the value
                print("--set wants NAME=VALUE (letters, digits and _ in the name, the value on one line): " + s)
                return 2
            item = model.rows.get(k)
            if item is not None and item.get("linux") == "no":
                print("%s: %s. %s" % (k, texts.u("not_linux"), texts.u("why_" + (item.get("why") or "windows"))))
            model.choose(k, v)
            print("%s=%s (%s)" % (k, model.value(k)[0], model.value(k)[1]))
        return 0
    if a.list:
        if model.deck_by_arg_only():
            print(texts.u("deck_arg"))
        for p in model.table["pages"]:
            print("== " + texts.t(p["title"]))
            for it in p["items"]:
                if "key" in it:
                    v, src = model.value(it["key"])
                    use = "" if model.usable(it) else "  [" + (texts.u("not_linux") if it.get("linux") == "no" else "*") + "]"
                    print("  %-28s %-24s %s%s" % (it["key"], v, src, use))
        return 0
    curses_mod = None
    if not a.plain and sys.stdin.isatty() and sys.stdout.isatty():
        try:
            import curses as curses_mod
        except ImportError:
            curses_mod = None
    if curses_mod is None:
        try:
            PlainMenu(model, texts).run()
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
        curses_mod.wrapper(CursesMenu(model, texts, curses_mod, pad).run)
    except KeyboardInterrupt:          # Ctrl-C: every change is saved already; curses has put the terminal back
        pass
    except curses_mod.error as e:
        # A terminal curses can't drive (TERM names one this system has no description of, e.g. xterm-kitty over
        # ssh: "setupterm: could not find terminal"): the numbered menus instead. Changes made so far are saved.
        print("curses: %s" % e)
        try:
            PlainMenu(model, texts).run()
        except KeyboardInterrupt:
            print()
    finally:
        pad.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
