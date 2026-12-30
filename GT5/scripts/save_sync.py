#!/usr/bin/env python3
"""One save on several PCs, through a folder they share (OneDrive, Dropbox, Syncthing, a network drive).

    python scripts/save_sync.py on <folder>        sync the save in the game with that folder from now on
    python scripts/save_sync.py off                no more; what is in the folder stays there
    python scripts/save_sync.py sync [--before]    bring over what is newer, here or there; --before: a game is about to start
    python scripts/save_sync.py take <id>          both sides changed: this one goes on ("mine", or an id "sync" named)
    python scripts/save_sync.py settings on|off    settings come along too (never those of screen and controls)
    python scripts/save_sync.py status             what is set, and the folders of this PC that offer themselves
    python scripts/save_sync.py setup              the same as a small menu (bash GT5/play.sh sync)
    python scripts/save_sync.py before             play.sh and play.bat, before the game: sync, and ask here when it must be asked
    python scripts/save_sync.py after [--pid N]    the same two, beside the game: sync again once it has closed
    --json: one line of JSON instead of sentences (the launcher reads it).

What travels is what a save backup holds (save_backup.py). In the shared folder, under GT5 Save Sync/<title>:
    000012-<id>.zip     one state of the save, a normal backup zip. Written once, never changed
    000012-<id>.json    its record: which states it comes from ("before"), who made it, its sum. Written last: a state without
                        its record doesn't count
    open-<pc>.json      the game is open there, said again every four minutes. Older than 15 minutes: that PC is gone

Which side is newer is never read off a clock. A state names every state before it, so "theirs comes from mine" and "both went
on from the same one" can be told apart whatever the PCs think the time is. Two states neither of which comes from the other:
that is asked once, the other one goes to save_backups on this PC, and the next state names both as its past, so no other PC asks.

Nothing is ever half there. Going out: the zip is made here, checked, copied beside its place, read back, renamed, and then
its record the same way. Coming in: the zip is copied here and checked against its record, unpacked into a folder of its own,
each file checked and written through to the drive, the save as it was is backed up, and then only folders are renamed, with
save_profiles.py's journal: a power cut in the middle is finished by the same "repair" that finishes a profile switch.
"""
import argparse
import contextlib
import datetime
import hashlib
import json
import os
import re
import secrets
import shutil
import signal
import socket
import subprocess
import sys
import threading
import time
import zipfile
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import mod_profile as mp      # noqa: E402  (same folder: settings.bat and settings.sh)
import save_backup as sb      # noqa: E402  (what a save is, the backup zip)
import save_import as si      # noqa: E402  (which game a save is from, and whether it fits the one here)
import save_profiles as sp    # noqa: E402  (the lock, the journal, the profile that is in the game)

ROOT = HERE.parent
Fail = sb.Fail
FOLDER, STATE = "save_sync", "sync.json"
REMOTE = "GT5 Save Sync"
RECORD = re.compile(r"^(\d{6})-([0-9a-f]{16})\.json$")
KEEP = 4                      # states kept in the shared folder besides those nothing comes after
PAST = 3000                   # states a record names: years of playing
BEAT, OPEN = 240, 900         # seconds: "the game is open here" is said again; and believed for so long
CHUNK = 1 << 20
FULL = {28, 122, 112, 39}     # ENOSPC, EDQUOT, and Windows' own two for a full drive

# Settings that stay each PC's own though they stand beside others that travel: they belong to its screen, its loudspeakers,
# its files or a thing connected to it. Everything on the pages Graphics and Controls stays anyway.
OWN = {"GT5_HUD_WIDE", "GT5_MENU_FILL", "PS3_OUTSIDE_FOV", "PS3_COCKPIT_FOV", "PS3_HEADTRACK", "GT5_VOLUME", "GT5_MUSIC", "GT5_MUSIC_DIR",
       "PS3_USER_NAME", "PS3_AUDIO_CHANNELS", "GT5_MUTE_BACKGROUND", "GT5_TELEMETRY", "GT5_DASHBOARD", "GT5_DASHBOARD_PORT"}
GROUPS = {"Race", "HUD", "Camera", "Sound", "Mods"}


# ------------------------------------------------------------------ what is remembered here
def home(gt5):
    return Path(gt5) / FOLDER


def state(gt5):
    s = sp.read_json(home(gt5) / STATE)
    if not s or not s.get("folder"):
        return None
    if s.get("host") != socket.gethostname():             # a copy of an install on another PC: that one is somebody else
        s.update(host=socket.gethostname(), pc=secrets.token_hex(4), name=pc_name())
    return s


def keep(gt5, s):
    home(gt5).mkdir(parents=True, exist_ok=True)
    sp.write_whole(home(gt5) / STATE, s)


def pc_name():
    n = "".join(c for c in socket.gethostname().split(".")[0] if c.isprintable())[:24]
    return n or "PC"


def title_of(gt5):
    t = si.here(gt5)["title"]
    if not t:
        raise Fail("nosave", "There's no game here yet")
    return t


def place(s, gt5):
    return Path(s["folder"]) / REMOTE / title_of(gt5)


def answers(f, seconds=8.0, other=None):
    """f() on a thread of its own: a network drive that is gone can keep a question for minutes."""
    got = []

    def run():
        try:
            got.append(f())
        except OSError:
            pass
    t = threading.Thread(target=run, daemon=True)
    t.start()
    t.join(seconds)
    return got[0] if got else other


@contextlib.contextmanager
def locked(gt5, wait=120.0):
    """One tool at a time on this save. The one beside the game may still be at it when the launcher asks: that is waited for."""
    until = time.monotonic() + wait
    while True:
        try:
            sp.lock(gt5)
            break
        except Fail:
            unlock()                                        # (it may have got as far as the first of the two)
            if time.monotonic() >= until:
                raise
            time.sleep(0.3)
    try:
        yield
    finally:
        unlock()


def unlock():
    """The locks go with the process otherwise, and "after" lives as long as the game."""
    ct = sys.modules.get("course_tracks")
    held = [sp._lock_fd] + (list(ct._held_locks.values()) if ct else [])
    sp._lock_fd = None
    if ct:
        ct._held_locks.clear()
    for fd in held:
        if fd is not None:
            with contextlib.suppress(OSError):
                os.close(fd)


# ------------------------------------------------------------------ the save here
def sha(path, to=None):
    """A file's sum; to: it is copied there in the same go."""
    h = hashlib.sha256()
    out = open(to, "wb") if to else None
    try:
        with open(path, "rb") as f:
            for b in iter(lambda: f.read(CHUNK), b""):
                h.update(b)
                if out:
                    out.write(b)
        if out:
            out.flush()
            os.fsync(out.fileno())
    finally:
        if out:
            out.close()
    return h.hexdigest()


def print_of(sums):
    """One number for a whole save: its files' names and sums. Dates don't count."""
    h = hashlib.sha256()
    for n in sorted(sums):
        h.update(("%s\0%s\n" % (n, sums[n])).encode("utf-8", "surrogatepass"))
    return h.hexdigest()


def here_now(gt5):
    """-> (print or "" with no save, parts left out as too big)"""
    parts, left = sb.save_parts(gt5)
    if not any(n.startswith("savedata/") for n, _ in parts):
        return "", left
    return print_of({n: sha(f) for n, (f, _, _) in si.files_of(parts).items()}), left


def main_file(gt5):
    f = Path(gt5) / "gamedata" / "dev_hdd0" / "home" / "00000001" / "savedata" / (title_of(gt5) + "-GAME") / "GT5.0"
    return f if f.is_file() else None


def about(f):
    """What the player knows a save by: when it was written, its credits and levels."""
    out = dict(si.progress(f))
    with contextlib.suppress(OSError):
        out["played"] = int(f.stat().st_mtime)
    return out


# ------------------------------------------------------------------ settings
def shared_keys(gt5):
    """The settings that go along: the pages and groups named above, from the one list of the settings."""
    try:
        table = json.loads((Path(gt5) / "linux" / "settings_pages.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return set()
    keys = set()
    for p in table["pages"]:
        for r in p["rows"]:
            group = r.get("group") or [""]
            if p["id"] == "game" or p["id"] == "all" and (group[0] if isinstance(group, list) else group) in GROUPS:
                if r.get("key"):
                    keys.add(r["key"])
                for v in r.get("values") or []:
                    sets = v.get("sets") if isinstance(v, dict) else None
                    keys.update(re.findall(r"([A-Z][A-Z0-9_]+)=", sets) if isinstance(sets, str) else [k for k, *_ in sets or []])
    return keys - OWN


def menu(gt5):
    """linux/settings_menu.py's own reader and writer of settings.sh."""
    sys.path.insert(0, str(Path(gt5) / "linux"))
    try:
        import settings_menu
        return settings_menu.Model(str(gt5))
    finally:
        sys.path.pop(0)


def settings_here(gt5):
    """Those the player's file names. One it doesn't name is what this version of the port starts with: that says nothing."""
    keys, now = shared_keys(gt5), {}
    if os.name == "nt":
        now = mp.read_settings(mp.settings_file(gt5))
    elif keys:
        m = menu(gt5)
        now = {k: v for k, (how, v) in ((k, m.file.get(k)) for k in keys) if how}
    return {k: v for k, v in now.items() if k in keys}


def settings_in(gt5, base, theirs):
    """The other PC's settings, except those changed here since the last time (base; None: never yet)."""
    mine, keys = settings_here(gt5), shared_keys(gt5)
    todo = [(k, v) for k, v in sorted(theirs.items()) if k in keys and isinstance(v, str) and mine.get(k) != v
            and not (base is not None and k in mine and mine[k] != base.get(k)) and re.fullmatch(r"[^\"'%!^&|<>`$\\\x00-\x1f]*", v)]
    if todo and os.name == "nt":
        mp.write_switches(mp.settings_file(gt5), dict(todo))
    elif todo:
        menu(gt5).write(todo)


# ------------------------------------------------------------------ the states in the shared folder
class There:
    """The records of the shared folder as they are now."""

    def __init__(self, folder):
        self.dir = Path(folder)
        self.all, self.unread, self.open, broken = {}, False, [], 0
        for e in sorted(os.scandir(self.dir), key=lambda e: e.name) if self.dir.is_dir() else []:
            m = RECORD.match(e.name)
            if m:
                r = sp.read_json(e.path)                   # (one that is still on its way can be there in part)
                if r and r.get("id") == m.group(2) and isinstance(r.get("before"), list) and isinstance(r.get("zip"), str) and re.fullmatch(r"[\w-]+\.zip", r["zip"]):
                    r["n"] = int(m.group(1))
                    self.all[r["id"]] = r
                else:
                    broken = max(broken, int(m.group(1)))
            elif e.name.startswith("open-") and e.name.endswith(".json"):
                r = sp.read_json(e.path)
                if r:
                    self.open.append(dict(r, at=e.stat().st_mtime))
        self.unread = broken > max([r["n"] for r in self.all.values()], default=0)     # (an old one that stays broken is no news)
        past = {b for r in self.all.values() for b in r["before"]}
        self.heads = sorted((r for r in self.all.values() if r["id"] not in past), key=lambda r: (r["n"], r.get("made", 0)), reverse=True)

    def whole(self, r):
        """Its zip has arrived, as far as its size says."""
        try:
            return (self.dir / r["zip"]).stat().st_size == r["size"]
        except (OSError, KeyError):
            return False

    def playing(self, me):
        """Another PC with the game open, by what it said in the last quarter of an hour."""
        for r in self.open:
            if r.get("pc") != me and any(abs(time.time() - t) <= OPEN for t in (r.get("beat") or 0, r["at"])):
                return str(r.get("name") or "?")
        return ""


def full(e, there):
    if getattr(e, "errno", None) in FULL or getattr(e, "winerror", None) in FULL:
        return Fail("syncfull" if there else "space", "The shared folder is full" if there else "There isn't enough free space on this PC")
    return Fail("syncio" if there else "io", "%s (%s)" % ("The shared folder can't be written or read" if there else "The save's files can't be written or read", getattr(e, "strerror", None) or e))


def pack(gt5, dst, name):
    """The save here as a backup zip. -> (its record's part about the save, the parts left out)."""
    parts, left = sb.save_parts(gt5)
    files, sums, times = si.files_of(parts), {}, {}
    with zipfile.ZipFile(dst, "w", zipfile.ZIP_DEFLATED, compresslevel=1) as z:
        for n, p in parts:
            if p.is_dir():
                for d in [p] + sorted(x for x in p.rglob("*") if x.is_dir()):
                    if not any(sb.skip_child(x) for x in d.relative_to(p).parts):
                        z.writestr("/".join((n,) + d.relative_to(p).parts) + "/", "")
        for n, (f, _, ns) in files.items():
            h = hashlib.sha256()
            with open(f, "rb") as src, z.open(sb.zip_info(z, f, n), "w") as out:
                for b in iter(lambda: src.read(CHUNK), b""):
                    h.update(b)
                    out.write(b)
            sums[n], times[n] = h.hexdigest(), ns // 10**9
        z.writestr(sb.NOTE, json.dumps({"made": sp.now_stamp(), "name": name, "reason": "save sync", "auto": False, "files": len(files),
                                        "parts": [n for n, _ in parts], "left_out": left, "sums": sums, "times": times}, indent=1))
    if {n: x[1:] for n, x in si.files_of(sb.save_parts(gt5)[0]).items()} != {n: x[1:] for n, x in files.items()}:
        raise Fail("busy", "The save was written to meanwhile")
    with open(dst, "rb+") as f:
        os.fsync(f.fileno())
    check(dst, sums)
    return print_of(sums), left


def check(path, sums):
    """Every file of the zip, read back."""
    try:
        with zipfile.ZipFile(path) as z:
            for n, want in sums.items():
                h = hashlib.sha256()
                with z.open(n) as f:
                    for b in iter(lambda: f.read(CHUNK), b""):
                        h.update(b)
                if h.hexdigest() != want:
                    raise Fail("damaged", "A file in the copy of the save isn't the same as the original")
    except (zipfile.BadZipFile, KeyError, zlib.error, EOFError):
        raise Fail("damaged", "The copy of the save is damaged")


def remove(p):
    with contextlib.suppress(OSError):
        sp.remove(p)


def tidy(gt5, s, t):
    """What a stop in the middle left: here all of it is a copy of something, in the shared folder only what this PC began."""
    if not sp.journal_path(gt5).exists():
        for n in ("in", "out", "in.zip", "out.zip", STATE + ".tmp"):
            remove(home(gt5) / n)
    begun = s.get("begun")
    if begun:
        m = RECORD.match(begun + ".json")
        if m and m.group(2) not in t.all:
            for n in (begun + ".zip.part", begun + ".zip", begun + ".json.tmp"):
                remove(t.dir / n)
        s.pop("begun")
        keep(gt5, s)


def record(gt5, s, t, now, more, data=None):
    """A new state in the shared folder. more: other states it comes after. data: the state whose zip it is (nothing is copied)."""
    before = []
    for r in [t.all[i] for i in [s.get("base")] + [m["id"] for m in more] if i in t.all]:
        before += [r["id"]] + r["before"]
    if s.get("base") and s["base"] not in t.all:           # (its record is gone, its place in the past isn't)
        before = [s["base"]] + s.get("past", []) + before
    before = list(dict.fromkeys(before))[:PAST]
    n = 1 + max([t.all[i]["n"] for i in before if i in t.all] + [s.get("n", 0)])
    rid = secrets.token_hex(8)
    stem = "%06d-%s" % (min(n, 999999), rid)
    r = {"format": 1, "id": rid, "before": before, "pc": s["pc"], "name": s["name"], "made": int(time.time())}
    local = home(gt5) / "out.zip"
    if data is None:
        size = sum(x[1] for x in si.files_of(sb.save_parts(gt5)[0]).values())
        if shutil.disk_usage(str(gt5)).free < size + (64 << 20):
            raise Fail("space", "There isn't enough free space on this PC")
        f = main_file(gt5)
        if f is None:                                       # replays or a backup of the game's, but no save
            raise Fail("nosave", "There's no save yet: play the game once first")
        home(gt5).mkdir(exist_ok=True)
        try:
            now, _ = pack(gt5, local, s["name"])
        except OSError as e:
            remove(local)
            raise full(e, False)
        r.update(about(f), kind=si.save_version(f), zip=stem + ".zip", size=local.stat().st_size, print=now)
    else:
        r.update({k: data[k] for k in ("zip", "size", "sha256", "print", "kind", "played", "credits", "aspec_level", "bspec_level") if k in data})
    r["settings"] = dict(next((t.all[i]["settings"] for i in before if i in t.all and isinstance(t.all[i].get("settings"), dict)), {}))
    if s.get("settings"):                                  # (else not ours to decide: what the state before had goes on)
        r["settings"].update(settings_here(gt5))
    try:
        t.dir.mkdir(parents=True, exist_ok=True)
        s["begun"] = stem
        keep(gt5, s)
        if data is None:
            free = answers(lambda: shutil.disk_usage(str(t.dir)).free, 8.0)
            if free is not None and free < r["size"] + (1 << 20):
                raise Fail("syncfull", "The shared folder is full")
            part = t.dir / (stem + ".zip.part")
            r["sha256"] = sha(local, part)
            if sha(part) != r["sha256"]:
                raise Fail("damaged", "The copy in the shared folder isn't the same as the original")
            os.replace(part, t.dir / r["zip"])
        sp.write_whole(t.dir / (stem + ".json"), r)
    except OSError as e:
        for x in (stem + ".zip.part", stem + ".zip" if data is None else "", stem + ".json.tmp"):
            if x and not (t.dir / (stem + ".json")).exists():
                remove(t.dir / x)
        raise full(e, True)
    finally:
        remove(local)
    r["n"] = n
    done(gt5, s, r)
    prune(t.dir)
    return r


def done(gt5, s, r):
    """Save and state are the same now."""
    if s.get("settings") and isinstance(r.get("settings"), dict):
        settings_in(gt5, s.get("set"), r["settings"])
    s.update(base=r["id"], past=r["before"], n=r["n"], print=r["print"], at=int(time.time()), by=r.get("name", ""))
    if s.get("settings"):
        s["set"] = r.get("settings") or {}
    s.pop("begun", None)
    keep(gt5, s)


def prune(folder):
    """The newest few stay, and whatever nothing comes after. A record goes before its zip: one without a zip would be waited for."""
    with contextlib.suppress(OSError):
        t = There(folder)
        old = sorted((r for r in t.all.values() if r not in t.heads), key=lambda r: (r["n"], r.get("made", 0)), reverse=True)[KEEP - 1:]
        for r in old:
            os.remove(t.dir / ("%06d-%s.json" % (r["n"], r["id"])))
        used = {r["zip"] for r in There(folder).all.values()}
        for r in old:
            if r["zip"] not in used:
                remove(t.dir / r["zip"])


def fetch(gt5, t, r):
    """A state's zip, copied here and checked against its record. -> (where, its note)"""
    if not t.whole(r):
        raise Fail("late", "The save of %s isn't here yet" % r.get("name", "?"))
    home(gt5).mkdir(exist_ok=True)
    to = home(gt5) / "in.zip"
    try:
        if shutil.disk_usage(str(gt5)).free < r["size"] + (64 << 20):
            raise Fail("space", "There isn't enough free space on this PC")
        if sha(t.dir / r["zip"], to) != r.get("sha256"):
            raise Fail("late", "The save of %s isn't whole in the shared folder" % r.get("name", "?"))
    except OSError as e:
        remove(to)
        bad = full(e, False)
        raise bad if bad.why == "space" else full(e, True)
    note = sb.read_note(to)
    if not note or not isinstance(note.get("parts"), list) or not isinstance(note.get("sums"), dict) or print_of(note["sums"]) != r["print"]:
        raise Fail("damaged", "The save in the shared folder is damaged")
    return to, note


def unpack(gt5, src, note, skip):
    """The zip's parts, each file checked and on the drive, in a folder beside the save. -> [(where it is, where it goes)]"""
    top, moves = home(gt5) / "in", []
    remove(top)
    parts = [str(p) for p in note["parts"] if str(p) not in skip and not sb.game_part(p)]
    for p in parts:
        t = sb.target_of(gt5, p)
        if t is None or not si.plain(p.split("/")):
            raise Fail("damaged", "The save in the shared folder has a file in it that isn't a save's")
        moves.append((top / Path(*p.split("/")), t))
    sums, times = note["sums"], note.get("times") or {}
    if shutil.disk_usage(str(gt5)).free < 2 * src.stat().st_size + (64 << 20):
        raise Fail("space", "There isn't enough free space on this PC")
    with zipfile.ZipFile(src) as z:
        for i in z.infolist():
            bits = i.filename.rstrip("/").split("/")
            if not any(i.filename.rstrip("/") == p or i.filename.startswith(p + "/") for p in parts):
                continue
            if not si.plain(bits):
                raise Fail("damaged", "The save in the shared folder has a name in it that can't be used here")
            to = top.joinpath(*bits)
            if i.is_dir():
                to.mkdir(parents=True, exist_ok=True)
                continue
            to.parent.mkdir(parents=True, exist_ok=True)
            h = hashlib.sha256()
            with z.open(i) as f, open(to, "wb") as g:
                for b in iter(lambda: f.read(CHUNK), b""):
                    h.update(b)
                    g.write(b)
                g.flush()
                os.fsync(g.fileno())
            if h.hexdigest() != sums.get(i.filename) or sha(to) != sums[i.filename]:
                raise Fail("damaged", "A file of the save isn't the same as in the shared folder")
            with contextlib.suppress(OSError, OverflowError, ValueError, TypeError):
                os.utime(to, (times[i.filename], times[i.filename]) if i.filename in times else None)
    there = {n for n, x in ((n, top.joinpath(*n.split("/"))) for n in sums) if x.is_file()}
    if there != {n for n in sums if not any(n == k or n.startswith(k + "/") for k in skip)}:
        raise Fail("damaged", "A file of the save is missing in the shared folder")
    return [(a, b) for a, b in moves if a.exists()]


def bring(gt5, s, t, r, name=None):
    """Another PC's state becomes the save here. name: the save as it was is kept as a backup of that name for good, else as one of
    the few automatic ones."""
    if open_here(gt5):
        raise Fail("game", "Close the game first")
    fit = si.fits(r.get("kind", ""), title_of(gt5), "", si.here(gt5))
    if fit != "yes":
        raise Fail(fit, "The save of %s is from another version of the game than the one here" % r.get("name", "?"))
    src, note = fetch(gt5, t, r)
    live, left = sb.save_parts(gt5)
    # A folder too big for a backup, there or here, stays each PC's own: it is in no zip, so none is taken for its being gone.
    skip = {"usrdir/" + x for x in left} | {"usrdir/" + str(x) for x in note.get("left_out") or []}
    live = [(n, p) for n, p in live if n not in skip]
    try:
        moves_in = unpack(gt5, src, note, skip)
        if live:
            sb.backup(gt5, "before the save of %s came in" % r.get("name", "?"), sync=name is None, name=name or "", whole=False)
    except (OSError, zipfile.BadZipFile, zlib.error, EOFError) as e:
        remove(home(gt5) / "in")
        raise full(e, False) if isinstance(e, OSError) else Fail("damaged", "The save in the shared folder is damaged")
    except Fail:
        remove(home(gt5) / "in")
        raise
    out = home(gt5) / "out"
    remove(out)
    moves = [(sp.rel(gt5, p), sp.rel(gt5, out / Path(*n.split("/")))) for n, p in live] + [(sp.rel(gt5, a), sp.rel(gt5, b)) for a, b in moves_in]
    sp.pdir(gt5).mkdir(parents=True, exist_ok=True)
    try:
        sp.same_drive(gt5, [sp.ab(gt5, x) for m in moves for x in m])
    except Fail:
        remove(home(gt5) / "in")
        raise
    if open_here(gt5):                                      # started while all that was read
        remove(home(gt5) / "in")
        raise Fail("game", "Close the game first")
    j = {"what": "sync", "moves": [list(m) for m in moves], "done": 0, "mode": "forward", "made": sp.now_stamp()}
    try:
        sp.write_whole(sp.journal_path(gt5), j)
        sp.run_journal(gt5, j)
    except OSError as e:                                    # a file of the save is open in another program: all of it back
        try:
            j["mode"] = "back"
            sp.write_whole(sp.journal_path(gt5), j)
            sp.finish_journal(gt5, j)
        except OSError:
            raise Fail("half", "The save is being put in place and couldn't be finished yet. Nothing is lost: it is finished the next time")
        remove(home(gt5) / "in")
        raise full(e, False)
    sp.finish_journal(gt5, j)
    done(gt5, s, r)
    for n in ("in", "out", "in.zip"):
        remove(home(gt5) / n)


# ------------------------------------------------------------------ what has to be done
def choice(r, mine=False):
    out = {"id": "mine" if mine else r["id"], "here": mine, "name": r.get("name", "?")}
    out.update({k: r[k] for k in ("played", "credits", "aspec_level", "bspec_level") if k in r})
    return out


def paused(gt5, s):
    """Another profile than the one that is synced is in the game: nothing may come or go."""
    st = sp.read_state(gt5)
    return bool(st and (st["active"], made(st)) != (s.get("profile", ""), s.get("made", "")))


def made(st):
    """When the profile in the game was made: a deleted one's number is given out again."""
    return st["made"].get(st["active"], "")


def look(gt5, s):
    """-> (what to do, There, print of the save here, the state it is about or [the states to choose from])"""
    if paused(gt5, s):
        return "paused", None, "", None
    d = place(s, gt5)
    t = answers(lambda: There(d) if Path(s["folder"]).is_dir() else None, 15.0)
    if t is None:
        return "away", None, "", None
    now, _ = here_now(gt5)
    twin = next((r for r in t.heads if now and r["print"] == now and r["id"] != s.get("base")), None)
    if twin and (not s.get("base") or s["base"] in twin["before"] or s["base"] not in t.all):
        return "twin", t, now, twin                        # the same save already: only not written down here yet
    # One from before ours is no other's: the shared folder is an older copy of itself then, or ours was taken out of it.
    base, others = s.get("base", ""), [r for r in t.heads if r["id"] != s.get("base") and r["id"] not in s.get("past", [])]
    changed = bool(now) and (not base or now != s.get("print"))
    if not others:
        said = s.get("set") if s.get("set") is not None or not t.heads or t.heads[0].get("settings") else {}
        moved = s.get("settings") and said is not None and any(said.get(k) != v for k, v in settings_here(gt5).items())
        if changed or now and base not in t.all:
            return "out", t, now, None
        return ("reset", t, now, t.heads[0]) if moved and now and t.heads else ("same" if now else "empty", t, now, None)
    if len(others) == 1 and (not now or not changed and base in others[0]["before"]):
        return "in", t, now, others[0]
    return "ask", t, now, others


def sync(gt5, before=False):
    if not state(gt5):
        return {"state": "off"}
    with locked(gt5):
        s = state(gt5)                                      # (what stood there before the wait may be out of date)
        return step(gt5, s, before) if s else {"state": "off"}


def step(gt5, s, before):
    if open_here(gt5):                                      # half a save may be on the drive: it is synced when the game has closed
        return {"state": "game", "folder": s["folder"], "name": s["name"]}
    sp.repair(gt5)
    out = {"folder": s["folder"], "name": s["name"]}
    try:
        what, t, now, r = look(gt5, s)
    except OSError as e:
        raise full(e, True)
    if t:
        tidy(gt5, s, t)
    if what == "twin":
        done(gt5, s, r)
        return step(gt5, s, before) if len(t.heads) > 1 else dict(out, state="same")
    if before and what in ("same", "out", "in", "empty") and t:
        other = t.playing(s["pc"])
        if other:                                           # what is there now isn't what that PC will leave
            return dict(out, state="open", pc=other)
    if before and t and (t.unread or what == "in" and not t.whole(r)):
        return dict(out, state="late", pc=r["name"] if what == "in" and r else "")
    if what == "out":
        record(gt5, s, t, now, [])
    elif what == "reset":
        record(gt5, s, t, now, [], data=r)
    elif what == "in":
        try:
            bring(gt5, s, t, r)
        except Fail as e:
            if e.why == "late" and before:
                return dict(out, state="late", pc=r.get("name", ""))
            if e.why in ("title", "newer", "mod", "maybe", "unread"):
                return dict(out, state="version", why=e.why, pc=r.get("name", ""))
            raise
        return dict(out, state="in", pc=r.get("name", ""))
    elif what == "ask":
        # The one here isn't among them when it is only an older one of what went on elsewhere.
        old = not now or now == s.get("print") and any(s.get("base") in x["before"] for x in r)
        f = main_file(gt5)
        mine = [] if old else [choice(dict(about(f) if f else {}, name=s["name"]), True)]
        return dict(out, state="ask", choices=mine + [dict(choice(x), late=not t.whole(x)) for x in r])
    return dict(out, state=what)


def take(gt5, which):
    """The answer to "ask". The others go to save_backups here first; the new state has all of them in its past."""
    if not state(gt5):
        return {"state": "off"}
    with locked(gt5):
        s = state(gt5)
        if not s:
            return {"state": "off"}
        sp.repair(gt5)
        try:
            what, t, now, others = look(gt5, s)
            if t:
                tidy(gt5, s, t)
            if what != "ask":                               # it was answered on another PC meanwhile
                return step(gt5, s, False)
            r = next((x for x in others if x["id"] == which), None)
            if which != "mine" and not r:
                raise Fail("late", "That save isn't in the shared folder any more")
            for x in others:
                if x is not r:
                    try:
                        aside(gt5, t, x)
                    except Fail as e:
                        if e.why not in ("late", "damaged"):
                            raise                           # (one that isn't whole there is whole on the PC it is from, which
                                                            # puts it aside itself when this answer reaches it)
            if r:
                bring(gt5, s, t, r, name=s["name"])
                record(gt5, s, t, r["print"], others, data=r)
            else:
                record(gt5, s, t, now, others)
        except OSError as e:
            raise full(e, True)
    return {"state": "in" if r else "out", "folder": s["folder"], "name": s["name"], "pc": r["name"] if r else ""}


def aside(gt5, t, r):
    """A state nobody goes on with, as a backup of this PC's own list."""
    src, _ = fetch(gt5, t, r)
    folder = sb.backup_dir(gt5)
    try:
        folder.mkdir(parents=True, exist_ok=True)
        stamp = datetime.datetime.fromtimestamp(r.get("played") or r.get("made") or time.time()).strftime("%Y%m%d-%H%M%S")
        out, n = folder / ("save-%s.zip" % stamp), 1
        while out.exists():
            if sha(out) == r["sha256"]:                     # kept already, by a try that was stopped later on
                return
            n += 1
            out = folder / ("save-%s-%d.zip" % (stamp, n))
        part = out.with_suffix(".part")
        sha(src, part)
        os.replace(part, out)
    except OSError as e:
        raise full(e, False)


# ------------------------------------------------------------------ on, off, what is there
def places():
    """The shared folders this PC has already: [(name, folder)]."""
    out, user = [], Path.home()
    for k in ("OneDriveConsumer", "OneDrive", "OneDriveCommercial"):
        if os.environ.get(k):
            out.append(("OneDrive", Path(os.environ[k])))
    for f in [Path(os.environ[k]) / "Dropbox" / "info.json" for k in ("LOCALAPPDATA", "APPDATA") if os.environ.get(k)] + [user / ".dropbox" / "info.json"]:
        for v in (sp.read_json(f) or {}).values():
            if isinstance(v, dict) and v.get("path"):
                out.append(("Dropbox", Path(v["path"])))
    out += [("OneDrive", user / "OneDrive"), ("Dropbox", user / "Dropbox"), ("Google Drive", Path("G:/My Drive") if os.name == "nt" else user / "Google Drive"),
            ("Nextcloud", user / "Nextcloud"), ("Syncthing", user / "Sync")]
    seen, good = set(), []
    for n, p in out:
        if os.path.normcase(str(p)) not in seen and answers(p.is_dir, 2.0, False):
            seen.add(os.path.normcase(str(p)))
            good.append({"name": n, "folder": str(p)})
    return good


def turn_on(gt5, folder):
    d = Path(os.path.abspath(os.path.expanduser(folder)))
    for up in (d, d.parent):                                # the folder another PC made was chosen, or the title's in it
        if up.name == REMOTE:
            d = up.parent
            break
    if not answers(d.is_dir, 15.0, False):
        raise Fail("syncaway", "The folder %s isn't there" % d)
    inside = os.path.normcase(os.path.realpath(d)) + os.sep
    if inside.startswith(os.path.normcase(os.path.realpath(gt5)) + os.sep):
        raise Fail("syncinside", "That folder is part of the game's own")
    t = title_of(gt5)
    try:
        (d / REMOTE / t).mkdir(parents=True, exist_ok=True)
        probe = d / REMOTE / t / ("try-%s.tmp" % secrets.token_hex(4))
        probe.write_bytes(b"x")
        probe.unlink()
    except OSError as e:
        raise full(e, True)
    with locked(gt5):
        sp.repair(gt5)
        s = state(gt5) or {"host": socket.gethostname(), "pc": secrets.token_hex(4), "name": pc_name(), "settings": False}
        st = sp.ensure_state(gt5)
        s.update(folder=str(d), profile=st["active"], made=made(st))
        keep(gt5, s)
    return status(gt5)


def turn_off(gt5):
    s = state(gt5)
    if s:
        with locked(gt5):
            with contextlib.suppress(OSError):
                os.remove(place(s, gt5) / ("open-%s.json" % s["pc"]))
            os.remove(home(gt5) / STATE)
    return status(gt5)


def turn_settings(gt5, on):
    s = state(gt5)
    if s:
        with locked(gt5):
            s.update(settings=on, set=None)                 # as if never yet: what the shared folder has comes first
            r = sp.read_json(place(s, gt5) / ("%06d-%s.json" % (s["n"], s["base"]))) if on and s.get("base") else None
            if r and isinstance(r.get("settings"), dict) and r["settings"]:
                settings_in(gt5, None, r["settings"])
                s["set"] = r["settings"]
            keep(gt5, s)
    return status(gt5)


def status(gt5):
    s = state(gt5)
    if not s:
        return {"state": "off", "places": places()}
    return {"state": "on", "folder": s["folder"], "there": bool(answers(Path(s["folder"]).is_dir, 5.0, False)), "name": s["name"], "settings": bool(s.get("settings")),
            "paused": paused(gt5, s), "at": s.get("at", 0), "by": s.get("by", ""), "places": places()}


# ------------------------------------------------------------------ beside the game
class Game:
    """The game of this install, by the number it writes into hdd1/gt5.lock (src/gt5_onegame.c), or the one play.sh becomes."""

    def __init__(self, gt5, pid=0):
        self.lock, self.pid, self.h = Path(gt5) / "hdd1" / "gt5.lock", pid, None

    def find(self):
        if os.name != "nt":
            return bool(self.pid)
        import ctypes
        from ctypes import wintypes as w
        k = self.k = ctypes.WinDLL("kernel32", use_last_error=True)
        k.CreateFileW.restype = k.OpenProcess.restype = w.HANDLE
        k.CreateFileW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID, w.DWORD, w.DWORD, w.HANDLE]
        k.OpenProcess.argtypes = [w.DWORD, w.BOOL, w.DWORD]
        k.ReadFile.argtypes = [w.HANDLE, w.LPVOID, w.DWORD, w.LPDWORD, w.LPVOID]
        k.CloseHandle.argtypes = [w.HANDLE]
        k.WaitForSingleObject.argtypes = [w.HANDLE, w.DWORD]
        k.QueryFullProcessImageNameW.argtypes = [w.HANDLE, w.DWORD, w.LPWSTR, w.LPDWORD]
        # (opened so that it is in nobody's way: the game takes the file for itself, to be gone with it)
        f = k.CreateFileW(str(self.lock), 0x80000000, 7, None, 3, 0, None)
        if f in (None, w.HANDLE(-1).value):
            return False
        b, n = ctypes.create_string_buffer(8192), w.DWORD()
        k.ReadFile(f, b, 8191, ctypes.byref(n), None)
        k.CloseHandle(f)
        m = re.match(rb"(\d+) \d*\s*([^\r\n]*)", b.value)
        self.h = k.OpenProcess(0x00100000 | 0x1000, False, int(m.group(1))) if m else None
        if self.h and m.group(2):                           # the file outlives a power cut, and its number is another program's then
            name, n = ctypes.create_unicode_buffer(4096), w.DWORD(4096)
            if k.QueryFullProcessImageNameW(self.h, 0, name, ctypes.byref(n)) and name.value.lower() != m.group(2).decode("utf-8", "replace").lower():
                self.close()
        return bool(self.h)

    def close(self):
        if self.h:
            self.k.CloseHandle(self.h)
            self.h = None

    def alive(self, seconds):
        """Waits so long at most; False once it is gone."""
        if os.name == "nt":
            return self.k.WaitForSingleObject(self.h, int(seconds * 1000)) == 0x102
        time.sleep(seconds)
        try:
            os.kill(self.pid, 0)
        except ProcessLookupError:
            return False
        except PermissionError:
            pass
        return True


def open_here(gt5):
    """This install's game is open."""
    if os.name == "nt":
        g = Game(gt5)
        there = g.find() and g.alive(0)
        g.close()
        return there
    mine = os.path.realpath(gt5) + os.sep
    for d in Path("/proc").glob("[0-9]*"):
        with contextlib.suppress(OSError):
            exe = os.readlink(d / "exe")
            if exe.startswith(mine) and re.match(r"gt5(\.|$| \(deleted\))", os.path.basename(exe)):
                return True
    return False


def after(gt5, pid=0, start=90.0, every=2.0, beat=BEAT):
    """Says every few minutes that the game is open here, and syncs once it has closed."""
    s = state(gt5)
    if not s:
        return {"state": "off"}
    g = Game(gt5, pid)
    until = time.monotonic() + start
    while not g.find():
        if time.monotonic() > until:
            return {"state": "nogame"}
        time.sleep(min(every, 0.5))
    for x in ("SIGTERM", "SIGHUP", "SIGINT"):                # the terminal or Steam ends all of the game's programs with it
        with contextlib.suppress(AttributeError, ValueError, OSError):
            signal.signal(getattr(signal, x), signal.SIG_IGN)
    said, mark = 0.0, None
    while g.alive(every):
        if not said or time.monotonic() - said >= beat:
            said = time.monotonic()
            if not paused(gt5, s):
                mark = place(s, gt5) / ("open-%s.json" % s["pc"])
                answers(lambda: sp.write_whole(mark, {"pc": s["pc"], "name": s["name"], "beat": int(time.time())}) if mark.parent.is_dir() else None, 10.0)
    r = {}
    for wait in (0, 3, 10):
        time.sleep(wait)
        try:
            r = sync(gt5)
        except Fail as e:
            r = {"state": "failed", "why": e.why, "text": e.text}
        if r.get("state") not in ("away", "failed"):
            break
    if mark:
        answers(lambda: os.remove(mark), 10.0)
    return r


# ------------------------------------------------------------------ asked without the launcher
def words(c):
    out = [c["name"] + (" (this PC)" if c.get("here") else "")]
    with contextlib.suppress(OSError, OverflowError, ValueError, KeyError):
        out.append(datetime.datetime.fromtimestamp(c["played"]).strftime("%Y-%m-%d %H:%M"))
    if "aspec_level" in c:
        out.append("A-Spec %d" % c["aspec_level"])
    if "credits" in c:
        out.append("Cr. " + format(c["credits"], ","))
    return ", ".join(out)


def pick(title, lines):
    """One of the lines, in the terminal or in a window; None: no answer, or nobody to ask."""
    if sys.stdin and sys.stdin.isatty():
        print(title)
        for i, x in enumerate(lines, 1):
            print("  %d  %s" % (i, x))
        try:
            a = input("> ").strip()
        except (EOFError, KeyboardInterrupt):
            return None
        return int(a) - 1 if a.isdigit() and 1 <= int(a) <= len(lines) else None
    if os.name == "nt" or not (os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY")):
        return None
    numbered = [x for i, t in enumerate(lines) for x in (str(i + 1), t)]
    for cmd in (["kdialog", "--title", "Gran Turismo 5", "--menu", title] + numbered,
                ["zenity", "--list", "--title", "Gran Turismo 5", "--text", title, "--column", "", "--column", "", "--hide-column=1", "--hide-header", "--width=600"] + numbered):
        if shutil.which(cmd[0]):
            a = subprocess.run(cmd, capture_output=True, text=True).stdout.strip().split("|")[0]
            return int(a) - 1 if a.isdigit() and 1 <= int(a) <= len(lines) else None
    return None


def before(gt5):
    """-> 3: the player wants to wait, 4: the save isn't whole yet, else the game may start, whatever is wrong with the folder."""
    try:
        r = sync(gt5, before=True)
        if r["state"] == "ask":
            i = pick("Two saves went on by themselves. Which one do you want to play? The other one stays as a backup.", [words(c) for c in r["choices"]])
            r = take(gt5, r["choices"][i]["id"]) if i is not None else r
        elif r["state"] in ("late", "open", "version"):
            text = {"late": "The newest save%s isn't here yet." % (" of " + r["pc"] if r.get("pc") else ""), "open": "The game is still open on %s." % r.get("pc", ""),
                    "version": "The save of %s needs the same version of the game here." % r.get("pc", "")}[r["state"]]
            if pick(text, ["Play anyway", "Not now"]) == 1:
                return 3
    except Exception as e:                                  # not a reason to keep anybody from playing, but for a save that isn't whole
        print("Save sync: " + (e.text if isinstance(e, Fail) else "%s: %s" % (type(e).__name__, e)))
        if sp.journal_path(gt5).exists():
            print("The save is still being put in place. Close the programs that have it open, then start the game again")
            return 4
        return 0
    print("Save sync: " + said(r))
    return 0


def folder_asked():
    if sys.stdin and sys.stdin.isatty():
        try:
            return input("Folder: ").strip().strip("'\"")
        except (EOFError, KeyboardInterrupt):
            return ""
    for cmd in (["kdialog", "--title", "Gran Turismo 5", "--getexistingdirectory", str(Path.home())], ["zenity", "--file-selection", "--directory", "--title", "Gran Turismo 5"]):
        if os.name != "nt" and shutil.which(cmd[0]):
            return subprocess.run(cmd, capture_output=True, text=True).stdout.strip()
    return ""


def setup(gt5):
    note = ""
    while True:
        s = status(gt5)
        if s["state"] == "off":
            lines = ["%s: %s" % (p["name"], p["folder"]) for p in s["places"]] + ["Another folder"]
            i = pick(note or "A folder your PCs share. The save goes there after each game and comes from there before the next.", lines)
            if i is None:
                return 0
            f = s["places"][i]["folder"] if i < len(s["places"]) else folder_asked()
        else:
            i = pick(note or "Save sync: " + s["folder"], ["Sync now", "Settings too: " + ("on" if s["settings"] else "off"), "Another folder", "Turn off"])
            if i is None:
                return 0
            f = folder_asked() if i == 2 else ""
        note = ""
        try:
            if f:
                turn_on(gt5, f)
            elif s["state"] == "on" and i == 1:
                turn_settings(gt5, not s["settings"])
            elif s["state"] == "on" and i == 3:
                turn_off(gt5)
            if f or s["state"] == "on" and i == 0:
                r = sync(gt5)
                if r["state"] == "ask":
                    c = r["choices"]
                    k = pick("Which save goes on? The other one stays as a backup.", [words(x) for x in c])
                    r = take(gt5, c[k]["id"]) if k is not None else r
                note = "Save sync: " + said(r)
        except Fail as e:
            note = e.text


def said(r):
    pc = r.get("pc") or "the other PC"
    return {"off": "off", "same": "nothing new", "out": "saved to the shared folder", "in": "the save of %s is here" % pc, "ask": "two saves went on by themselves",
            "late": "the newest save isn't here yet", "open": "the game is still open on %s" % pc, "away": "the shared folder isn't there",
            "paused": "off while another profile is in the game", "empty": "no save yet", "version": "the save of %s needs the same version of the game" % pc,
            "nogame": "the game didn't start", "game": "the game is open", "failed": r.get("text", "")}.get(r.get("state"), str(r.get("state")))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=["on", "off", "sync", "take", "settings", "status", "setup", "before", "after"])
    ap.add_argument("arg", nargs="?")
    ap.add_argument("--before", action="store_true")
    ap.add_argument("--pid", type=int, default=0)
    ap.add_argument("--gt5", default=str(ROOT))
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args(argv)
    for x in (sys.stdout, sys.stderr):
        with contextlib.suppress(AttributeError, ValueError):
            x.reconfigure(encoding="utf-8")
    if (a.what in ("on", "take", "settings")) != (a.arg is not None) or a.what == "settings" and a.arg not in ("on", "off"):
        ap.error("on takes a folder, take an id, settings on or off")
    try:
        if a.what == "before":
            return before(a.gt5)
        if a.what == "setup":
            return setup(a.gt5)
        r = after(a.gt5, a.pid) if a.what == "after" else turn_on(a.gt5, a.arg) if a.what == "on" else turn_off(a.gt5) if a.what == "off" else \
            sync(a.gt5, a.before) if a.what == "sync" else take(a.gt5, a.arg) if a.what == "take" else \
            turn_settings(a.gt5, a.arg == "on") if a.what == "settings" else status(a.gt5)
    except (Fail, OSError) as e:
        if not isinstance(e, Fail):
            e = full(e, False)
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else e.text)
        return 1
    if a.json:
        print(json.dumps(dict(r, ok=True)))
    elif a.what in ("on", "off", "settings", "status"):
        print("Save sync: " + (r["folder"] + (" (paused)" if r["paused"] else "") + (", settings too" if r["settings"] else "") if r["state"] == "on" else "off"))
        for p in r["places"] if r["state"] == "off" else []:
            print("  %-12s %s" % (p["name"], p["folder"]))
    else:
        print("Save sync: " + said(r))
        for c in r.get("choices", []):
            print("  %-16s  %s" % (c["id"], words(c)))
    return 0


if __name__ == "__main__":
    code = main()
    with contextlib.suppress(OSError, ValueError, AttributeError):
        sys.stdout.flush()                                  # (pythonw has none)
    os._exit(code)                                          # (a question to a drive that never answers must not hold the end up)
