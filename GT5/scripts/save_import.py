#!/usr/bin/env python3
"""Bring a GT5 save over from RPCS3, or out of a zip.

    python scripts/save_import.py find                     RPCS3 folders with a GT5 save in the usual places of this PC
    python scripts/save_import.py look <folder>            the GT5 saves in one: RPCS3's folder, its dev_hdd0, or a copy of
                                                           a save (a folder <title>-GAME, or the one it is in), a
                                                           copy of this port, a backup of its save, or a zip with any
                                                           of these at any depth
    python scripts/save_import.py bring <folder> --title BCES00569 [--user 00000001] [--name "From RPCS3"]
    --json: one line of JSON instead of sentences (the launcher's window reads it).

RPCS3's folder is only read. The save comes in as a save profile of its own (save_profiles.py) and is switched to: the
save that was in the game stays as the profile it was, with a backup zip in save_backups besides, so nothing is ever
overwritten. What comes over is what a save backup holds: the save folders, and from the game's folder in RPCS3 the garage
pictures, replays, ghosts and tracks. The game's own data and updates there stay where they are.

Every file is copied, read back from the drive and compared with RPCS3's before the profile counts; one that differs, or
one RPCS3 changed meanwhile, ends it with nothing changed here.

Of a zip only the save's own files are unpacked, into a folder of their own beside the system's other temporary files. One
with a name in it that leads anywhere else ("..", a drive, a link) is refused as a whole, and so is one too big for a save.

Which version of the game a save is from is read in the save (src/gt5_savever.cpp tells the same way): its database has the
tables that version had, and a save of the GT5 Master Mod starts with another number. "fits" says what that means here:
    yes     it can be used
    maybe   it is from a later update than the one installed here: it may not work (asked first, --anyway)
    title   it is from another release of the game (Europe, North America, Asia): it can't be used
    newer   it is from an update and the game here is 1.00, where GT Mode would stop answering: update first
    mod     it is a save of the Master Mod, which the game reads only with that mod
    ps3     it was copied from a PS3, which encrypts its saves
    unread  it isn't a save this port knows, or the file is damaged
"""
import argparse
import contextlib
import datetime
import hashlib
import json
import lzma
import os
import re
import shutil
import stat
import struct
import sys
import tempfile
import time
import zipfile
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import game_version as gv     # noqa: E402  (same folder: the installed version, PARAM.SFO)
import save_backup as sb      # noqa: E402  (what a save is, the backup zip)
import save_edit as se        # noqa: E402  (a save's credits and levels)
import save_profiles as sp    # noqa: E402  (profiles and the switch, with its journal)

ROOT = HERE.parent
Fail = sb.Fail
GAME = re.compile(r"^([A-Z]{4}\d{5})-GAME$")
USER = re.compile(r"^\d{8}$")
MAX_SAVE = 64 << 20
ZIP_FILES, ZIP_SIZE = 50000, 2 << 30                       # more than any save has: files in a zip, bytes unpacked
ZIP_SAVES = 100                                            # as many as the list can show
TEMP = "gt5_import_"                                       # where a zip is unpacked
CHUNK = 1 << 20


# ------------------------------------------------------------------ what a save is from
def save_version(path):
    """-> "1.00", "2.xx", "2.11" (that one or later), "mod" (the Master Mod's) or "" (not a save this port knows)."""
    try:
        if not 48 <= path.stat().st_size <= MAX_SAVE:
            return ""
        raw = path.read_bytes()
        se.parse(raw)
        at, n, _ = se.db_block(raw)
    except (OSError, sb.Fail, se.Fail):
        return ""
    if raw[:4] == b"\0\0\0\xfa":
        return "mod"
    db = raw[at:at + n]
    return "1.00" if b"t_seasonal_event" not in db else "2.11" if b"t_academy_event" in db else "2.xx"


def progress(path):
    """The save's credits and levels, so the player knows it again; {} when they can't be read."""
    try:
        raw, spans = se.read_file(path)
        v = se.values(raw, spans)
        return {k: v[k] for k in ("credits", "aspec_level", "bspec_level") if k in v}
    except (OSError, sb.Fail, se.Fail):
        return {}


# ------------------------------------------------------------------ RPCS3's folders
def vfs_hdd0(rpcs3):
    """RPCS3's own setting for where dev_hdd0 is (config/vfs.yml, or vfs.yml in older versions); None = beside it."""
    for f in (rpcs3 / "config" / "vfs.yml", rpcs3 / "vfs.yml"):
        try:
            text = f.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        m = re.search(r"^\s*/dev_hdd0/\s*:\s*(.+?)\s*$", text, re.M)
        if m:
            p = m.group(1).strip("\"'")
            base = re.search(r"^\s*\$\(EmulatorDir\)\s*:\s*(.*?)\s*$", text, re.M)
            emu = base.group(1).strip("\"'") if base else ""
            p = p.replace("$(EmulatorDir)", emu or str(rpcs3) + os.sep)
            if Path(p).is_dir():
                return Path(p)
    return None


def hdd0_of(folder):
    """The dev_hdd0 a chosen folder belongs to, or None: the folder itself, one in it, or one it lies in."""
    folder = Path(folder)
    own = vfs_hdd0(folder)
    for d in [own] if own else []:
        if (d / "home").is_dir():
            return d
    for d in [folder / "dev_hdd0", folder / "gamedata" / "dev_hdd0", folder / "GT5" / "gamedata" / "dev_hdd0", folder] + list(folder.parents)[:6]:
        if (d / "home").is_dir() and (d.name.lower() == "dev_hdd0" or (d / "game").is_dir()):
            return d
    return None


def saves_in(folder):
    """[{user, title, dir, hdd0}] of the GT5 saves in a chosen folder."""
    out, seen = [], set()

    def take(d, user, hdd0):
        m = GAME.match(d.name)
        if m and (d / "GT5.0").is_file() and str(d) not in seen:
            seen.add(str(d))
            out.append({"user": user, "title": m.group(1), "dir": d, "hdd0": hdd0})

    folder = Path(folder)
    hdd0 = hdd0_of(folder)
    if hdd0:
        for u in sorted(x for x in (hdd0 / "home").iterdir() if x.is_dir() and USER.match(x.name)):
            if (u / "savedata").is_dir():
                for d in sorted((u / "savedata").iterdir()):
                    take(d, u.name, hdd0)
    if not out:                                            # a save copied out of RPCS3 on its own
        take(folder, "", None)
        if folder.is_dir():
            for d in sorted(folder.iterdir()):
                take(d, "", None)
    return out


def game_of(s):
    """The game's folder beside a save: in RPCS3's dev_hdd0; a copy of this port has it in hdd0 instead."""
    h = s["hdd0"]
    ours = h.parent.parent / "hdd0"
    return (ours if h.parent.name == "gamedata" and (ours / "game").is_dir() else h) / "game" / s["title"]


def parts_of(s):
    """[(name in a backup or a profile, path)] of one save and [folders left out as too big]: save_parts for RPCS3's
    folders. There the save folders of every game lie together: only this title's."""
    parts, left = [], []
    for d in sorted(s["dir"].parent.iterdir()):
        if d.is_dir() and d.name.startswith(s["title"] + "-"):
            parts.append(("savedata/" + d.name, d))
    usr = game_of(s) / "USRDIR" if s["hdd0"] else None
    if usr and usr.is_dir():
        for c in sorted(usr.iterdir()):
            if sb.skip_child(c.name) or sb.game_child(c.name) or c.is_symlink():
                continue
            if sb.tree_size(c) > sb.MAX_PART:
                left.append(c.name)
            else:
                parts.append(("usrdir/%s/%s" % (s["title"], c.name), c))
    return parts, left


# ------------------------------------------------------------------ a zip
NOZIP = "This file can't be used: "
DEVICE = re.compile(r"^(con|prn|aux|nul|com\d|lpt\d)\s*(\..*)?$", re.I)


def zip_bits(name):
    """A name in a zip as its parts. Fail for one that leads out of the folder it is unpacked into."""
    name = name.replace("\\", "/")
    bits = [b for b in name.rstrip("/").split("/") if b != "."]
    # Windows drops dots and blanks at the end of a name: ".. " would be "..", "x." would be "x".
    if name.startswith("/") or re.match(r"^[A-Za-z]:", name) or any(b != "" and b.rstrip(". ") == "" for b in bits):
        raise Fail("file", NOZIP + "it has a name that leads out of its folder (%r)" % name[:80])
    return tuple(bits)


def plain(bits):
    """Every part is a name a folder here can have as it stands."""
    return all(b and b == b.rstrip(". ") and not re.search(r'[\x00-\x1f:*?"<>|]', b) and not DEVICE.match(b) for b in bits)


def zip_saves(names):
    """{a file's parts: ...} of a zip -> [(where the save folders lie, title, user, where the game's folder is, PARAM.SFO)]."""
    out, used = [], set()
    for b in sorted(names):
        m = GAME.match(b[-2]) if len(b) > 1 and b[-1] == "GT5.0" and "__MACOSX" not in b else None
        if not m:
            continue
        if len(out) == ZIP_SAVES:
            raise Fail("file", NOZIP + "it has more than %d saves in it" % ZIP_SAVES)
        top, title = b[:-2], m.group(1)
        usr = sfo = None
        user = top[-2] if len(top) > 2 and top[-1] == "savedata" and top[-3] == "home" and USER.match(top[-2]) else ""
        if user:                                           # RPCS3's dev_hdd0
            game = top[:-3] + ("game", title)
            if top[-5:-3] == ("gamedata", "dev_hdd0"):     # a copy of this port has the game's folder in hdd0 instead
                game = top[:-5] + ("hdd0", "game", title)
            usr, sfo = game + ("USRDIR",), game + ("PARAM.SFO",)
        elif top[-1:] == ("savedata",):                    # a backup of this port (save_backup.py)
            usr = top[:-1] + ("usrdir", title)
        n = 1
        while not user or (title, user) in used:
            user, n = "%08d" % n, n + 1
        used.add((title, user))
        out.append((top, title, user, usr, sfo))
    return out


def unpack(path, to):
    """The saves of a zip, each below a folder of its own in `to` the way RPCS3 has them; -> those folders."""
    try:
        with zipfile.ZipFile(path) as z:
            infos = z.infolist()
            if len(infos) > ZIP_FILES:
                raise Fail("file", NOZIP + "it has too many files for a save")
            files, folders = {}, set()
            for i in infos:
                b = zip_bits(i.filename)
                if not b:
                    continue
                if b in files:
                    raise Fail("file", NOZIP + "it has the same file twice")
                if i.is_dir():
                    folders.add(b)
                elif stat.S_ISLNK(i.external_attr >> 16):
                    raise Fail("file", NOZIP + "it has a link in it")
                else:
                    files[b] = i
            tops, todo = [], []
            for n, (top, title, user, usr, sfo) in enumerate(zip_saves(files)):
                hdd0 = Path(to) / str(n) / "dev_hdd0"
                game = hdd0 / "game" / title

                def place(b):
                    k = len(top)
                    if b[:k] == top and len(b) > k and b[k].startswith(title + "-"):
                        return (hdd0 / "home" / user / "savedata").joinpath(*b[k:]) if plain(b[k:]) else None
                    k = len(usr or ())
                    if usr and b[:k] == usr and len(b) > k and not sb.skip_child(b[k]) and not sb.game_child(b[k]):
                        return (game / "USRDIR").joinpath(*b[k:]) if plain(b[k:]) else None
                    return game / "PARAM.SFO" if sfo and b == sfo else ""

                mine = [(b, i, place(b)) for b, i in files.items()] + [(b, None, place(b)) for b in folders]
                if any(x[2] is None for x in mine):
                    raise Fail("file", NOZIP + "a file in it has a name that can't be used here")
                todo += [(i, d) for _, i, d in mine if d != ""]
                tops.append(hdd0.parent)
            # Two names that are one here (Windows makes no difference between a and A), or a file where a folder is.
            whole = {str(d).casefold() for i, d in todo if i}
            if len(whole) < sum(1 for i, _ in todo if i) or any(str(p).casefold() in whole for i, d in todo for p in ([d] if i is None else []) + list(d.parents)):
                raise Fail("file", NOZIP + "it has two files of one name")
            size = sum(i.file_size for i, _ in todo if i)  # (a zip can't hold more of a file than it says: it isn't read further)
            if size > ZIP_SIZE:
                raise Fail("file", NOZIP + "it is too big for a save (%.0f MB)" % (size / 1048576))
            if todo and shutil.disk_usage(str(to)).free < size + (64 << 20):
                raise Fail("space", "There isn't enough free space to unpack the save (%.0f MB)" % (size / 1048576))
            root = os.path.realpath(to) + os.sep
            for i, d in todo:
                if not os.path.realpath(d).startswith(root):
                    raise Fail("file", NOZIP + "it has a name that leads out of its folder")
                if i is None:
                    d.mkdir(parents=True, exist_ok=True)
                    continue
                d.parent.mkdir(parents=True, exist_ok=True)
                with z.open(i) as f, open(d, "xb") as g:
                    shutil.copyfileobj(f, g, CHUNK)
                try:                                       # 1980-01-01 is a zip's word for "no date"
                    t = time.mktime(i.date_time + (0, 0, -1)) if i.date_time[:3] != (1980, 1, 1) else 0
                    os.utime(d, (t, t))
                except (ValueError, OverflowError, OSError):
                    pass
            return tops
    except (zipfile.BadZipFile, zlib.error, lzma.LZMAError, struct.error, EOFError, ValueError, MemoryError, NotImplementedError, RuntimeError) as e:
        # (RuntimeError: a password; ValueError: also a name that isn't text)
        raise Fail("file", NOZIP + "it isn't a zip, is damaged or has a password (%s)" % " ".join(str(e).split())[:80])
    except OSError as e:
        if e.errno is not None:
            raise
        raise Fail("file", NOZIP + "it is damaged (%s)" % str(e)[:80])      # (bz2)


def tidy():
    """What an import that was ended while it unpacked left behind, once it is a day old."""
    try:
        old = [e for e in os.scandir(tempfile.gettempdir()) if e.name.startswith(TEMP) and e.is_dir(follow_symlinks=False)]
    except OSError:
        return
    for e in old:
        try:
            st = os.lstat(e.path)
            if not getattr(st, "st_reparse_tag", 0) and time.time() - st.st_mtime > 86400:
                shutil.rmtree(e.path, ignore_errors=True)  # (a link in it goes, what it leads to stays)
        except OSError:
            pass


@contextlib.contextmanager
def saves_of(folder):
    """The GT5 saves in a chosen folder or zip, for as long as they are needed."""
    if not Path(folder).is_file():
        yield saves_in(folder)
        return
    tidy()
    with tempfile.TemporaryDirectory(prefix=TEMP, ignore_cleanup_errors=True) as t:
        yield [s for top in unpack(folder, t) for s in saves_in(top)]


# ------------------------------------------------------------------ does it fit
def here(gt5):
    g = gv.Game(str(gt5))
    title = g.title
    if not title:                                          # no disc folder: the title of the save that is here
        sd = Path(gt5) / "gamedata" / "dev_hdd0" / "home" / "00000001" / "savedata"
        found = [m.group(1) for m in (GAME.match(d.name) for d in sorted(sd.iterdir())) if m] if sd.is_dir() else []
        title = found[0] if len(found) == 1 else ""
    return {"title": title, "version": g.version(), "mod": bool(g.mod())}


def fits(kind, title, rpcs3_version, h):
    if not kind:
        return "unread"
    if h["title"] and title != h["title"]:
        return "title"
    if kind == "mod":
        return "yes" if h["mod"] else "mod"
    if kind == "1.00":
        return "yes"
    if h["version"] == "01.00":
        return "newer"
    # An update here too. RPCS3 says which one the save was played with last; without that, 2.11's tables need 2.11.
    v = rpcs3_version or ("02.11" if kind == "2.11" else "")
    return "maybe" if v > h["version"] else "yes"


def played(f):
    """When the save was written, "" when the file's date can't be one (before 1980: lost on the way here)."""
    try:
        d = datetime.datetime.fromtimestamp(f.stat().st_mtime)
    except (OSError, OverflowError, ValueError):
        return ""
    return d.strftime("%Y-%m-%d %H:%M") if d.year >= 1980 else ""


def describe(folder, gt5):
    h = here(gt5)
    with saves_of(folder) as saves:
        out = rows(saves, h, gt5)
    if Path(folder).is_file():
        called = sb.note_name(sb.read_note(folder))
        for x in out:
            x.update(folder=str(folder), name=called)
    return {"folder": str(folder), "here": {"title": h["title"], "version": gv.shown(h["version"]), "mod": h["mod"]}, "saves": out}


def rows(saves, h, gt5=None):
    """gt5: also with what is in each save, pictures included (save_look.py)."""
    out = []
    for s in saves:
        f = s["dir"] / "GT5.0"
        ver = ""
        if s["hdd0"]:
            sfo = gv.read_sfo(str(game_of(s) / "PARAM.SFO")).get("APP_VER", "")
            ver = gv.norm(sfo) if sfo else ""
        kind = save_version(f)
        # The save itself says at least 1.00 or an update; RPCS3's folder says which one is installed now.
        shown = {"1.00": "1.00", "mod": "2.11", "": ""}.get(kind, gv.shown(ver) if ver > "01.00" else "2.11" if kind == "2.11" else "2.xx")
        fit = fits(kind, s["title"], ver if kind in ("2.xx", "2.11") else "", h)
        if fit == "unread" and (s["dir"] / "PARAM.PFD").is_file():      # the PS3's list of keys: only a save from one has it
            fit = "ps3"
        out.append(dict(progress(f), title=s["title"], user=s["user"], folder=str(s["dir"]), version=shown, master_mod=kind == "mod",
                        played=played(f), fits=fit))
        if gt5:
            import save_look as sl                         # (not at the top: it imports this file)
            out[-1]["look"] = sl.glance(gt5, sl.Folder(parts_of(s)[0]), s["title"])
    out.sort(key=lambda x: x["played"], reverse=True)
    return out


# ------------------------------------------------------------------ the usual places
def places():
    home = Path.home()
    out = []
    if os.name == "nt":
        tops = [home / n for n in ("Desktop", "Downloads", "Documents", "Games")] + [home]
        one = os.environ.get("OneDrive")
        if one:
            tops += [Path(one) / "Desktop", Path(one) / "Documents"]
        for c in "CDEFGHIJKLMNOPQRSTUVWXYZ":
            tops += [Path(c + ":\\")] + [Path(c + ":\\") / n for n in ("Games", "Emulators", "Emulation", "Emu", "Downloads", "Program Files")]
    else:
        out = [home / ".config" / "rpcs3", home / ".var" / "app" / "net.rpcs3.RPCS3" / "config" / "rpcs3"]
        tops = [home, home / "Games", home / "Emulation", home / "Downloads", Path("/run/media"), Path("/mnt")]
    return out, tops


def find(gt5, seconds=6.0, tops=None):
    """RPCS3's folders with a GT5 save in them, looked for in the usual places only, two folders deep, a few seconds at
    most. RPCS3 has no fixed place on Windows: what isn't found is chosen by hand."""
    fixed, usual = places()
    end = time.monotonic() + seconds
    root = os.path.normcase(str(Path(gt5).resolve().parent))
    got, seen = [], set()

    def is_rpcs3(d):
        return (d / "dev_hdd0" / "home").is_dir() or (d / "rpcs3.exe").is_file()

    def take(d):
        key = os.path.normcase(str(d))
        if key in seen or key == root or key.startswith(root + os.sep):   # the port's own copy, for updates
            return
        seen.add(key)
        if is_rpcs3(d) and saves_in(d):
            got.append(d)

    def walk(d, deep):
        if time.monotonic() > end:
            return
        try:
            kids = sorted((e for e in os.scandir(d) if e.is_dir(follow_symlinks=False)), key=lambda e: "rpcs3" not in e.name.lower())
        except OSError:
            return
        for e in kids:
            if time.monotonic() > end or e.name.startswith(("$", ".")) or e.name.lower() in ("windows", "node_modules", "appdata"):
                continue
            p = Path(e.path)
            try:
                take(p)
                if deep or "rpcs3" in e.name.lower():
                    walk(p, deep - 1 if deep else 0) if deep or not is_rpcs3(p) else None
            except OSError:
                continue

    for d in fixed:
        try:
            take(d)
        except OSError:
            pass
    for t in usual if tops is None else [Path(t) for t in tops]:
        if t.is_dir():
            walk(t, 1)
    return got


# ------------------------------------------------------------------ bring it over
def digest(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(CHUNK), b""):
            h.update(b)
    return h.digest()


def copy_checked(src, dst):
    """One file, read once and written, then the copy read back from the drive."""
    h = hashlib.sha256()
    with open(src, "rb") as f, open(dst, "wb") as g:
        for b in iter(lambda: f.read(CHUNK), b""):
            h.update(b)
            g.write(b)
        g.flush()
        os.fsync(g.fileno())
    if digest(dst) != h.digest():
        raise Fail("differs", "The copy of %s isn't the same as the original; nothing was changed here" % src.name)
    shutil.copystat(src, dst)


def files_of(parts):
    """{name in a backup or a profile: (path, size, time)}: every file of the save as it is at this moment."""
    out = {}
    for n, p in parts:
        for f in sorted(p.rglob("*")) if p.is_dir() else [p]:
            if f.is_file() and not any(sb.skip_child(x) for x in f.relative_to(p).parts):
                st = f.stat()
                out[n + "/" + f.relative_to(p).as_posix() if p.is_dir() else n] = (f, st.st_size, st.st_mtime_ns)
    return out


def bring(folder, gt5, title, user="", name="", anyway=False):
    with saves_of(folder) as saves:
        return bring_one(saves, folder, gt5, title, user, name, anyway)


def bring_one(saves, folder, gt5, title, user, name, anyway):
    gt5 = Path(gt5)
    if sb.game_running():
        raise Fail("game", "Close the game first")
    found = [s for s in saves if s["title"] == title and (not user or s["user"] == user)]
    if not found:
        raise Fail("nothing", "There's no GT5 save of %s in %s" % (title, folder))
    s = found[0]
    why = rows([s], here(gt5))[0]["fits"]
    if why == "maybe" and not anyway:
        raise Fail("maybe", "This save is from a later update than the game here: it may not work (--anyway brings it over)")
    if why not in ("yes", "maybe"):
        raise Fail(why, {"title": "This save is from another release of the game (%s): it can't be used here" % title,
                         "newer": "This save is from an update of the game and the one here is 1.00: update it first "
                                  "(launcher: Help > Game version and DLC)",
                         "mod": "This save is from the GT5 Master Mod: install that mod first (launcher: Mods)",
                         "ps3": "This save is encrypted: it was copied from a PS3",
                         "unread": "This save can't be read"}[why])
    parts, left = parts_of(s)
    files = files_of(parts)
    size = sum(x[1] for x in files.values())
    sp.lock(gt5)
    sp.repair(gt5)
    if shutil.disk_usage(str(gt5)).free < 2 * size + (64 << 20):
        raise Fail("space", "There isn't enough free space for the save (%.0f MB)" % (size / 1048576))
    st = sp.ensure_state(gt5)
    pid = sp.next_id(gt5, st)
    name = sp.unique_name(st, sp.clean_name(name) or ("Imported" if Path(folder).is_file() else "From RPCS3"))
    part = sp.pdir(gt5) / (pid + ".part")
    try:
        if part.exists():
            sp.remove(part)
        for n, p in parts:                                 # an empty folder is still part of a save
            (part / Path(*n.split("/"))).parent.mkdir(parents=True, exist_ok=True)
            if p.is_dir():
                (part / Path(*n.split("/"))).mkdir(exist_ok=True)
        for n, (f, _, _) in files.items():
            dst = part / Path(*n.split("/"))
            dst.parent.mkdir(parents=True, exist_ok=True)
            copy_checked(f, dst)
        if files_of(parts) != files:                       # the save's files belong together: all of one moment, or none
            raise Fail("changed", "The save changed while it was read: close RPCS3 and try again. Nothing was changed here")
        # the save the game writes next must be a file it can write
        for f in part.rglob("*"):
            if f.is_file():
                os.chmod(f, 0o644)
        try:
            kept = sb.backup(gt5, "before an imported save", auto=True)["name"]
        except Fail as e:
            if e.why != "nosave":
                raise
            kept = ""
        os.rename(part, sp.pdir(gt5) / pid)                # whole, or not there at all
    except (OSError, Fail) as e:
        try:
            sp.remove(part)
        except OSError:
            pass
        if isinstance(e, Fail):
            raise
        raise Fail("io", "The save couldn't be copied (%s); nothing was changed here" % (e.strerror or e))
    st["names"][pid] = name
    st["made"][pid] = sp.now_stamp()
    sp.save_state(gt5, st)
    try:
        r = sp.cmd_switch(gt5, pid)
    except Fail:
        # Not switched: the profile goes again (RPCS3 still has the save), and everything is as it was. A switch that
        # stopped half-way keeps both: the next start finishes it.
        st = sp.read_state(gt5)
        if st and st["active"] != pid and not sp.journal_path(gt5).exists() and pid in st["names"]:
            sp.remove(sp.pdir(gt5) / pid)
            del st["names"][pid]
            st["made"].pop(pid, None)
            sp.save_state(gt5, st)
        raise
    return {"name": name, "id": pid, "from": r["from"], "files": len(files), "size": size, "backup": kept, "left_out": left, "kept": r.get("kept", "")}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=["find", "look", "bring"])
    ap.add_argument("folder", nargs="?")
    ap.add_argument("--title", default="")
    ap.add_argument("--user", default="")
    ap.add_argument("--name", default="")
    ap.add_argument("--anyway", action="store_true")
    ap.add_argument("--gt5", default=str(ROOT))
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    if (a.what == "find") == bool(a.folder):
        ap.error("look and bring take a folder or a zip; find takes none")
    try:
        if a.what == "find":
            r = {"found": [describe(d, a.gt5) for d in find(a.gt5)]}
            text = "\n".join("%s: %d save(s)" % (f["folder"], len(f["saves"])) for f in r["found"]) or \
                   "No RPCS3 folder with a GT5 save in the usual places: name it with  save_import.py look <folder>"
        elif a.what == "look":
            r = describe(a.folder, a.gt5)
            text = "\n".join("%s  %s%s  last saved %s  fits: %s  %s" % (s["title"], s["version"] or "?", " Master Mod" if s["master_mod"] else "",
                                                                        s["played"], s["fits"], s["folder"]) for s in r["saves"]) or \
                   "There's no GT5 save in it."
        else:
            if not a.title:
                ap.error("bring needs --title (look shows it)")
            r = bring(a.folder, a.gt5, a.title, a.user, a.name, a.anyway)
            text = "The save is in the game as the profile %s (%d files, %.1f MB, each compared with the original). Your save from before " \
                   "is the profile %s%s." % (r["name"], r["files"], r["size"] / 1048576, r["from"],
                                             " and the backup " + r["backup"] if r["backup"] else "")
    except Fail as e:
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else e.text)
        return 1
    except OSError as e:
        t = "A folder or file couldn't be read (%s)" % (e.strerror or e)
        print(json.dumps({"ok": False, "why": "io", "text": t}) if a.json else t)
        return 1
    r["ok"] = True
    print(json.dumps(r, ensure_ascii=False) if a.json else text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
