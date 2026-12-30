#!/usr/bin/env python3
"""Puts the port into Steam's list of games, with its own pictures, and takes it out again.

    python steam_add.py add|remove|status [--steam <Steam's folder>] [--json]

On Windows the launcher goes in; on Linux the game (play.sh), through distrobox when this runs in such a box.

Steam keeps the games of other shops in userdata/<account>/config/shortcuts.vdf, one file for every account of this PC, and their
pictures in config/grid beside it. Every other entry stays byte for byte as it is (checked before the file is written; only the number
in front of an entry moves when one before it goes). The file before is kept beside it as shortcuts.gt5-backup.vdf. Steam reads the
file when it starts and writes it from memory while it runs, so nothing is done while it runs."""
import argparse
import contextlib
import json
import os
import re
import struct
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
NAME = "Gran Turismo 5"
PLACES = {"portrait": "p", "wide": "", "hero": "_hero", "logo": "_logo", "icon": "_icon"}      # our picture -> what follows the number in its name
KINDS = (".png", ".jpg", ".jpeg", ".ico", ".webp", ".tga")
OLD = set()                   # crc32 of pictures an earlier version came with: ours too
FULL = {28, 122, 112, 39}     # ENOSPC, EDQUOT, and Windows' own two for a full drive


class Fail(Exception):
    def __init__(self, why, text):
        super().__init__(text)
        self.why, self.text = why, text


# ------------------------------------------------------------------ the file
END, MAP, TEXT, INT = 8, 0, 1, 2
SIZES = {INT: 4, 3: 4, 4: 4, 6: 4, 7: 8, 10: 8}


class Entry:
    """key: its number; at..body..end: where it stands, its first byte, what comes after its name, and after its last byte."""
    def __init__(self, at, key, body):
        self.at, self.key, self.body, self.end, self.has = at, key, body, 0, {}

    def get(self, name, other=""):
        return self.has.get(name.lower(), (0, 0, 0, other))[3]


def word(d, i):
    e = d.index(b"\0", i)
    return d[i:e], e + 1


def fields(d, i, has):
    """The fields from i on to the end of this level: where it ends. has: name -> (type, first byte, after the last, value)."""
    while True:
        kind = d[i]
        if kind == END:
            return i + 1
        at = i
        name, i = word(d, i + 1)
        if kind == MAP:
            i, value = fields(d, i, {}), None
        elif kind == TEXT:
            value, i = word(d, i)
            value = value.decode("utf-8", "replace")
        elif kind in SIZES:
            value, i = int.from_bytes(d[i:i + SIZES[kind]], "little"), i + SIZES[kind]
            if i > len(d):
                raise ValueError("cut off")
        else:
            raise ValueError("a field of a kind this doesn't know")
        has[name.decode("utf-8", "replace").lower()] = (kind, at, i, value)


def read(d):
    """The entries, and where the next one would go. Nothing but a whole list counts: Fail."""
    try:
        if not d:
            return [], None
        name, i = word(d, 1)
        if d[0] != MAP or name.lower() != b"shortcuts":
            raise ValueError("it isn't the list")
        out = []
        while d[i] != END:
            if d[i] != MAP:
                raise ValueError("something else in the list")
            key, body = word(d, i + 1)
            e = Entry(i, key, body)
            e.end = i = fields(d, body, e.has)
            out.append(e)
        if d[i:] != bytes([END, END]):
            raise ValueError("more after its end")
        return out, i
    except (ValueError, IndexError) as e:
        raise Fail("list", "Steam's list can't be read (%s). Nothing was changed." % e) from e


def made(app, me):
    """A new entry as Steam writes one, without its number."""
    text = lambda n, v: b"\1" + n + b"\0" + v.encode("utf-8") + b"\0"
    num = lambda n, v: b"\2" + n + b"\0" + struct.pack("<I", v)
    return (num(b"appid", app) + text(b"AppName", NAME) + text(b"Exe", me["exe"]) + text(b"StartDir", me["dir"]) + text(b"icon", me["icon"]) +
            text(b"ShortcutPath", "") + text(b"LaunchOptions", me["options"]) + num(b"IsHidden", 0) + num(b"AllowDesktopConfig", 1) +
            num(b"AllowOverlay", 1) + num(b"OpenVR", 0) + num(b"Devkit", 0) + text(b"DevkitGameID", "") + num(b"DevkitOverrideAppID", 0) +
            num(b"LastPlayTime", 0) + text(b"FlatpakAppID", "") + b"\0tags\0\x08" + b"\x08")


def number(e):
    """The number Steam knows an entry by, and its pictures: written in it, or (older ones) made from its program and name."""
    return e.get("appid", 0) or zlib.crc32((e.get("exe") + e.get("appname")).encode("utf-8")) | 0x80000000


def with_us(d, me, icon):
    """The file with this install in it: (bytes, its number). icon(number): where its icon will be."""
    all_, at = read(d)
    mine = [e for e in all_ if me["is"](e)] or [e for e in all_ if me["was"](e)][:1]
    if mine:
        e, app = mine[0], number(mine[0])
        if me["is"](e):
            return d, app                                          # what the player changed about it stays
        out, last = [], e.at                                       # from a folder that is gone: this one takes its place
        for name, v in sorted((("exe", me["exe"]), ("startdir", me["dir"]), ("icon", icon(app)), ("launchoptions", me["moved"](e))),
                              key=lambda x: e.has.get(x[0], (0, 0))[1]):
            if name in e.has:
                _, a, b, _ = e.has[name]
                key = d[a:d.index(b"\0", a + 1) + 1]
                out += [d[last:a], key, v.encode("utf-8"), b"\0"]
                last = b
        return d[:e.at] + b"".join(out) + d[last:], app
    if at is None:
        d, at = b"\0shortcuts\0\x08\x08", 11
    app = zlib.crc32((me["exe"] + me["options"] + NAME).encode("utf-8")) | 0x80000000
    while any(number(e) == app for e in all_):
        app = app + 1 & 0xFFFFFFFF | 0x80000000
    n = max([int(e.key) for e in all_ if e.key.isdigit()], default=-1) + 1
    return d[:at] + b"\0%d\0" % n + made(app, dict(me, icon=icon(app))) + d[at:], app


def without_us(d, me):
    """The file without it: (bytes, the numbers it had)."""
    all_, at = read(d)
    mine = [e for e in all_ if me["is"](e)]
    if not mine:
        return d, []
    # Steam counts its entries from 0 on. A gap could end the list early, so those after ours move up as Steam would write them.
    counted = [e.key for e in all_] == [b"%d" % i for i in range(len(all_))]
    out, n = [d[:all_[0].at]], 0
    for e in all_:
        if e not in mine:
            out.append(b"\0" + (b"%d" % n if counted else e.key) + b"\0" + d[e.body:e.end])
            n += 1
    return b"".join(out) + d[at:], [number(e) for e in mine]


def same(was, now, me):
    """Everything but this install's entry is as it was (one from a folder that is gone may have become it)."""
    a, b = ([(e, d[e.body:e.end]) for e in read(d)[0] if not me["is"](e)] for d in (was, now))
    after = [x for _, x in b]
    return [x for _, x in a] == after or any(me["was"](e) and [x for _, x in a[:i] + a[i + 1:]] == after for i, (e, _) in enumerate(a))


# ------------------------------------------------------------------ this install
def plain(p):
    return os.path.normcase(os.path.normpath(p.strip().strip('"')))


def here(root):
    """What goes into the list, and how it is known again: "is" this install, "was" one whose folder is gone."""
    env, root = os.environ, Path(root)
    if os.name == "nt":
        exe = next((p for p in (root / "GT5Launcher.exe", root / "GT5" / "GT5Launcher.exe") if p.is_file()), None)
        if exe is None:
            raise Fail("nolauncher", "GT5Launcher.exe isn't there.")

        def was(e):
            p = plain(e.get("exe"))
            return os.path.basename(p) == "gt5launcher.exe" and not os.path.exists(p) and os.path.exists(os.path.splitdrive(p)[0] + os.sep)
        return {"exe": '"%s"' % exe, "dir": '"%s"' % (str(exe.parent).rstrip("\\") + "\\"), "options": "", "was": was, "moved": lambda e: e.get("launchoptions"),
                "is": lambda e: plain(e.get("exe")) == plain(str(exe))}
    if not (root / "GT5" / "play.sh").is_file():
        raise Fail("nolauncher", "GT5/play.sh isn't there.")
    return on_linux(root.as_posix() + "/GT5", env.get("CONTAINER_ID", ""), env.get("HOME", ""), os.path.exists)


def on_linux(gt5, box, home, there):
    """The game itself. In a distrobox (box: its name) Steam, outside, has to go through distrobox-enter; /run/host is the outside."""
    play = gt5 + "/play.sh"
    if box:
        enter = next((p for p in ("/usr/bin/distrobox-enter", "/usr/local/bin/distrobox-enter", home + "/.local/bin/distrobox-enter")
                      if there(p if home and p.startswith(home + "/") else "/run/host" + p)), "/usr/bin/distrobox-enter")
        exe, options = enter, '-n %s -- bash "%s"' % (box, play)
    else:
        exe, options = next((p for p in ("/usr/bin/bash", "/bin/bash") if there(p)), "/bin/sh"), '"%s"' % play
    return {"exe": '"%s"' % exe, "dir": '"%s/"' % gt5, "options": options, "is": lambda e: starts(e) == play,
            "was": lambda e: starts(e) != "" and not there(starts(e)), "moved": lambda e: e.get("launchoptions").replace(starts(e), play)}


def starts(e):
    """The play.sh an entry starts, however the player wrote it down."""
    m = re.search(r'(?:"([^"]*/GT5/play\.sh)"|\'([^\']*/GT5/play\.sh)\'|((?:[^\s"\'\\]|\\.)*/GT5/play\.sh))(?!["\']?\s+(?:settings|sync|steam))', e.get("launchoptions") + " " + e.get("exe"))
    return "" if not m else m.group(1) or m.group(2) or re.sub(r"\\(.)", r"\1", m.group(3))


# ------------------------------------------------------------------ Steam
def steams(given=None):
    """The folders of Steam on this PC. (Not Flatpak's or Snap's on Linux: they can't start a program outside their box.)"""
    if given:
        maybe = [given]
    elif os.name == "nt":
        import winreg
        maybe = []
        for where, key, value in ((winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam", "SteamPath"), (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath")):
            with contextlib.suppress(OSError), winreg.OpenKey(where, key) as k:
                maybe.append(winreg.QueryValueEx(k, value)[0])
    else:
        home = Path.home()
        maybe = [home / p for p in (".steam/steam", ".local/share/Steam", ".steam/debian-installation")]
    out = []
    for p in maybe:
        with contextlib.suppress(OSError):
            p = Path(os.path.realpath(p))
            if p.is_dir() and p not in out and ((p / "userdata").is_dir() or (p / "steam.exe").is_file() or (p / "steam.sh").is_file()):
                out.append(p)
    return out


def accounts(folders):
    return [u / "config" for s in folders if (s / "userdata").is_dir() for u in sorted((s / "userdata").iterdir())
            if u.name.isdigit() and int(u.name) and (u / "config").is_dir()]


def in_proc(proc):
    for p in Path(proc).iterdir():
        with contextlib.suppress(OSError):
            if p.name.isdigit() and (p / "comm").read_text().strip() == "steam":
                return True
    return False


def running(folders):
    if os.name != "nt":
        return in_proc("/proc")                                    # (a distrobox sees the programs outside it too)
    import ctypes
    from ctypes import wintypes as w
    k = ctypes.WinDLL("kernel32", use_last_error=True)

    class One(ctypes.Structure):
        _fields_ = [("size", w.DWORD), ("usage", w.DWORD), ("pid", w.DWORD), ("heap", ctypes.c_size_t), ("module", w.DWORD), ("threads", w.DWORD),
                    ("parent", w.DWORD), ("pri", w.LONG), ("flags", w.DWORD), ("exe", w.WCHAR * 260)]
    k.CreateToolhelp32Snapshot.restype = k.OpenProcess.restype = w.HANDLE
    k.CreateToolhelp32Snapshot.argtypes, k.OpenProcess.argtypes, k.CloseHandle.argtypes = [w.DWORD, w.DWORD], [w.DWORD, w.BOOL, w.DWORD], [w.HANDLE]
    k.Process32FirstW.argtypes = k.Process32NextW.argtypes = [w.HANDLE, ctypes.POINTER(One)]
    k.QueryFullProcessImageNameW.argtypes = [w.HANDLE, w.DWORD, w.LPWSTR, ctypes.POINTER(w.DWORD)]
    shot = k.CreateToolhelp32Snapshot(2, 0)
    if shot in (None, w.HANDLE(-1).value):
        return True                                                # can't tell: as if it ran
    ours, one = {plain(str(s)) for s in folders}, One(size=ctypes.sizeof(One))
    try:
        more = k.Process32FirstW(shot, ctypes.byref(one))
        while more:
            if one.exe.lower() == "steam.exe":
                buf, n, h = ctypes.create_unicode_buffer(4096), w.DWORD(4096), k.OpenProcess(0x1000, False, one.pid)
                known = bool(h) and bool(k.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(n)))
                if h:
                    k.CloseHandle(h)
                if not known or plain(os.path.dirname(os.path.realpath(buf.value))) in ours:
                    return True
            more = k.Process32NextW(shot, ctypes.byref(one))
    finally:
        k.CloseHandle(shot)
    return False


# ------------------------------------------------------------------ writing
def put(path, data):
    """The whole file or none of it."""
    fd, tmp = tempfile.mkstemp(prefix=path.name + ".", suffix=".tmp", dir=path.parent)
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        if os.name != "nt":
            os.chmod(tmp, path.stat().st_mode & 0o777 if path.exists() else 0o644)
        os.replace(tmp, path)
    except BaseException:
        with contextlib.suppress(OSError):
            os.unlink(tmp)
        raise


def bytes_of(path):
    try:
        return path.read_bytes()
    except FileNotFoundError:
        return b""


def pictures(root):
    out = {}
    for name in PLACES:
        with contextlib.suppress(OSError):
            out[name] = (Path(root) / "launcher" / "steam" / (name + ".png")).read_bytes()
    return out


def pictures_in(grid, app, pics):
    """Ours, where the player has none of their own. What was put there."""
    put_there = []
    try:
        for name, data in pics.items():
            stem = "%d%s" % (app, PLACES[name])
            there = [grid / (stem + k) for k in KINDS if (grid / (stem + k)).exists()]
            if there and any(zlib.crc32(bytes_of(p)) not in OLD for p in there):
                continue
            grid.mkdir(exist_ok=True)
            put(grid / (stem + ".png"), data)
            put_there.append(grid / (stem + ".png"))
    except OSError:
        pictures_out(put_there, pics)
        raise
    return put_there


def pictures_out(paths, pics):
    ours = {zlib.crc32(d) for d in pics.values()} | OLD
    for p in paths:
        with contextlib.suppress(OSError):
            if p.is_file() and zlib.crc32(p.read_bytes()) in ours:
                p.unlink()


def write(f, was, now, me):
    if now == was:
        return
    if not same(was, now, me):
        raise Fail("list", "Steam's list would have changed elsewhere. Nothing was changed.")
    if was:
        put(f.with_name("shortcuts.gt5-backup.vdf"), was)
    put(f, now)


def change(root, folders, add, me=None):
    me, pics = me or here(root), pictures(root)
    if not folders:
        raise Fail("nosteam", "Steam isn't on this PC.")
    if not accounts(folders):
        raise Fail("nouser", "Nobody has signed in to Steam here yet.")
    if running(folders):
        raise Fail("steamup", "Close Steam first.")
    try:
        for c in accounts(folders):
            read(bytes_of(c / "shortcuts.vdf"))                    # all of them, before the first is written
        for c in accounts(folders):
            one(c, me, pics, add)
    except OSError as e:
        if e.errno in FULL or getattr(e, "winerror", None) in FULL:
            raise Fail("steamfull", "Steam's drive is full.") from e
        raise Fail("steamio", "Steam's folder can't be read or written (%s)." % (e.strerror or e)) from e
    return status(root, folders, me)


def one(config, me, pics, add):
    """One account's list and pictures."""
    f, grid = config / "shortcuts.vdf", config / "grid"
    was = bytes_of(f)
    if not add:
        now, apps = without_us(was, me)
        write(f, was, now, me)
        return pictures_out([grid / ("%d%s.png" % (a, p)) for a in apps for p in PLACES.values()], pics)
    now, app = with_us(was, me, lambda n: str(grid / ("%d_icon.png" % n)))
    new = pictures_in(grid, app, pics)
    try:
        write(f, was, now, me)
    except (OSError, Fail):
        pictures_out(new, pics)
        raise


def status(root, folders, me=None):
    """state: none (no Steam, or no account), off, part (not in every account's list), on."""
    all_, n = accounts(folders), 0
    if not all_:
        return {"state": "none"}
    me = me or here(root)
    for c in all_:
        with contextlib.suppress(Fail, OSError):
            n += any(me["is"](e) for e in read(bytes_of(c / "shortcuts.vdf"))[0])
    return {"state": "on" if n == len(all_) else "part" if n else "off", "accounts": len(all_)}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=["add", "remove", "status"])
    ap.add_argument("--steam", help="Steam's folder")
    ap.add_argument("--root", default=str(ROOT), help=argparse.SUPPRESS)
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args(argv)
    for x in (sys.stdout, sys.stderr):
        with contextlib.suppress(AttributeError, ValueError):
            x.reconfigure(encoding="utf-8")
    try:
        s = steams(a.steam)
        r = status(a.root, s) if a.what == "status" else change(a.root, s, a.what == "add")
    except (Fail, OSError) as e:
        why, text = (e.why, e.text) if isinstance(e, Fail) else ("steamio", "Steam's folder can't be read (%s)." % (e.strerror or e))
        print(json.dumps({"ok": False, "why": why, "text": text}) if a.json else text)
        return 1
    print(json.dumps(dict(r, ok=True)) if a.json else {"on": "Gran Turismo 5 is in Steam.", "part": "Gran Turismo 5 is in Steam for some accounts of this PC.",
                                                       "off": "Gran Turismo 5 isn't in Steam.", "none": "Steam isn't on this PC, or nobody has signed in to it yet."}[r["state"]])
    return 0


if __name__ == "__main__":
    sys.exit(main())
